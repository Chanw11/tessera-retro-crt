// Adapted from ESP32 CRT Monitor by chrismaddahl. See LICENSE.
#include <math.h>

#include "modes.h"
#include "rng.h"

namespace esphome::retro_crt {

namespace {

constexpr int W = CrtBuffer::W;
constexpr int H = CrtBuffer::H;
// Feuer und Plasma rechnen auf einem 120x120-Raster (2x2 Pixel je Zelle) -
// ein Viertel der Rechenzeit und der typische VGA-Demo-Look.
constexpr int G = 120;

// Richtungen im 3D-Gitter der Rohre
const int8_t DIRS[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};

void hsv(float h, uint8_t* rgb) {  // h in [0,1), volle Sättigung/Helligkeit
  h = h - floorf(h);
  const float x = h * 6;
  const int i = (int)x;
  const float f = x - i;
  const uint8_t q = (uint8_t)(255 * (1 - f)), t = (uint8_t)(255 * f);
  const uint8_t c[6][3] = {{255, t, 0}, {q, 255, 0}, {0, 255, t}, {0, q, 255}, {t, 0, 255}, {255, 0, q}};
  memcpy(rgb, c[i % 6], 3);
}

class ColorDemo : public Mode {
 public:
  uint8_t decay() const override { return 0; }
  const uint8_t* palette() const override { return pal_; }

 protected:
  uint8_t pal_[256 * 3]{};
  float t_ = 0;
  void tick(float dt) { t_ = fmodf(t_ + dt, 3600.0f); }
};

class PipesDemo final : public ColorDemo {
 public:
  void begin() override { resetPipes(); setPipesPalette(); }
  void update(float dt) override { updatePipes(dt); }
  void render(CrtBuffer& fb) override { memcpy(fb.data, pipeImg_, W * H); }

 private:
  // ---------------------------------------------------------------- 3D-Rohre
  // Rohre wachsen Zelle für Zelle durch ein 3D-Gitter (Perspektive, Tiefenpuffer).
  // Gezeichnet als dicht gesetzte, schattierte Kugeln: ergibt runde Rohre und an
  // den Knicken Kugelgelenke. Ist genug gewachsen, wird der Schirm geleert.
  static constexpr int PN = 9;                // Gitterzellen je Achse
  static constexpr float PD = 12.0f;          // Kameraabstand
  // Fit even the nearest corner, including a wider joint and pixel rounding.
  static constexpr float JOINT = 0.35f;
  static constexpr float EXTENT = (PN - 1) / 2.0f;
  static constexpr float PF = (W / 2 - 5) * (PD - EXTENT) / (EXTENT + JOINT);
  static constexpr float PR = 0.27f;          // Rohrradius in Zellen
  static constexpr int PIPE_HUES = 6;
  static constexpr int PIPE_SHADES = 42;      // Helligkeitsstufen je Farbe
  static constexpr int PIPE_LIMIT = 220;      // Segmente bis zum Neustart
  static constexpr float PIPE_SPEED = 5.0f;   // Zellen pro Sekunde
  static constexpr float PIPE_STEP = 0.05f;   // Abstand der Kugeln (Zellanteil)

  void setPipesPalette() {
    static const uint8_t HUE[PIPE_HUES][3] = {{255, 54, 35}, {41, 246, 127}, {85, 111, 255},
                                              {255, 190, 29}, {31, 212, 255}, {244, 60, 195}};
    memset(pal_, 0, sizeof(pal_));
    for (int h = 0; h < PIPE_HUES; ++h) {
      for (int l = 0; l < PIPE_SHADES; ++l) {
        const float f = l / (float)(PIPE_SHADES - 1);
        uint8_t* c = pal_ + (1 + h * PIPE_SHADES + l) * 3;
        for (int k = 0; k < 3; ++k) {
          const float b = HUE[h][k];
          const float v = f < 0.8f ? b * (0.12f + 0.88f * f / 0.8f) : b + (255 - b) * ((f - 0.8f) / 0.2f);
          c[k] = (uint8_t)v;
        }
      }
    }
    pal_[255 * 3] = pal_[255 * 3 + 1] = pal_[255 * 3 + 2] = 255;
  }

  void resetPipes() {
    memset(pipeImg_, 0, sizeof(pipeImg_));
    memset(pipeZ_, 255, sizeof(pipeZ_));
    memset(pipeOcc_, 0, sizeof(pipeOcc_));
    pipeSegs_ = 0;
    pipeActive_ = false;
  }

  static float cellW(int c) { return c - (PN - 1) / 2.0f; }
  bool cellFree(int x, int y, int z) const {
    return x >= 0 && x < PN && y >= 0 && y < PN && z >= 0 && z < PN && !pipeOcc_[(z * PN + y) * PN + x];
  }
  void markCell(int x, int y, int z) { pipeOcc_[(z * PN + y) * PN + x] = 1; }

  void drawBall(float wx, float wy, float wz, float radius = PR) {
    const float d = wz + PD;
    const float sc = PF / d;
    const float sx = 120 + wx * sc, sy = 120 - wy * sc;
    const float r = radius * sc;
    const int ri = (int)ceilf(r);
    const int cx = (int)lroundf(sx), cy = (int)lroundf(sy);
    const int depth = (int)((wz + 5.0f) * 24);  // kleiner = näher
    const int base = 1 + pipeHue_ * PIPE_SHADES;
    const float inv = 1.0f / r;
    for (int dy = -ri; dy <= ri; ++dy) {
      const int py = cy + dy;
      if (py < 0 || py >= H) continue;
      const float ny = dy * inv;
      for (int dx = -ri; dx <= ri; ++dx) {
        const int px = cx + dx;
        if (px < 0 || px >= W) continue;
        const float nx = dx * inv;
        const float q = 1 - nx * nx - ny * ny;
        if (q <= 0) continue;
        const float nz = sqrtf(q);
        int z = depth - (int)(nz * r * 0.5f);
        if (z < 0) z = 0;
        const int idx = py * W + px;
        if (z > pipeZ_[idx]) continue;
        pipeZ_[idx] = (uint8_t)z;
        // Licht von links oben vorne, dazu ein Glanzpunkt
        float lam = -0.45f * nx - 0.6f * ny + 0.66f * nz;
        if (lam < 0) lam = 0;
        const float lam2 = lam * lam, lam4 = lam2 * lam2;
        float shade = 0.19f + 0.63f * lam + 0.34f * lam4 * lam4 * lam2;
        if (shade > 1) shade = 1;
        pipeImg_[idx] = (uint8_t)(base + (int)(shade * (PIPE_SHADES - 1)));
      }
    }
  }

  int projected(float x, float y, float z) const {
    const float sc = PF / (z + PD);
    return (int)lroundf(120 - y * sc) * W + (int)lroundf(120 + x * sc);
  }

  bool visibleStep(int d) const {
    const auto* dir = DIRS[d];
    const int x = pc_[0] + dir[0], y = pc_[1] + dir[1], z = pc_[2] + dir[2];
    if (!cellFree(x, y, z)) return false;
    // Avoid advancing down the view axis, or behind an existing run. The target
    // and midpoint must both clear the foreground, including the current cap.
    const float wx = cellW(x), wy = cellW(y), wz = cellW(z);
    const int tip = projected(wx, wy, wz);
    const int base = projected(cellW(pc_[0]), cellW(pc_[1]), cellW(pc_[2]));
    if (abs(tip % W - base % W) + abs(tip / W - base / W) < 3) return false;
    for (float t : {0.0f, 0.5f}) {
      const float depth = wz - dir[2] * t;
      const int at = projected(wx - dir[0] * t, wy - dir[1] * t, depth);
      if (pipeZ_[at] + 5 < (depth + 5) * 24) return false;
    }
    return true;
  }

  bool chooseDir() {
    const int old = pdir_;
    if (pdir_ < 0 || pdir_ >= 4 || !rng::chance(55) || !visibleStep(pdir_)) {
      int freeDirs[6], n = 0;
      for (int d = 0; d < 6; ++d)
        if (visibleStep(d)) freeDirs[n++] = d;
      if (!n) return false;
      pdir_ = freeDirs[rng::next() % n];
    }
    if (old != pdir_) drawBall(cellW(pc_[0]), cellW(pc_[1]), cellW(pc_[2]), JOINT);
    markCell(pc_[0] + DIRS[pdir_][0], pc_[1] + DIRS[pdir_][1], pc_[2] + DIRS[pdir_][2]);
    return true;
  }

  void spawnPipe() {
    // Retry once on an empty grid when the visible cells of this grid are full.
    for (int attempt = 0; attempt < 2; ++attempt) {
      for (int tries = 0; tries < 80; ++tries) {
        const int x = rng::range(0, PN - 1), y = rng::range(0, PN - 1), z = rng::range(0, PN - 1);
        if (!cellFree(x, y, z) || pipeZ_[projected(cellW(x), cellW(y), cellW(z))] != 255) continue;
        pc_[0] = x;
        pc_[1] = y;
        pc_[2] = z;
        pipeHue_ = (pipeHue_ + rng::range(1, PIPE_HUES - 1)) % PIPE_HUES;
        pdir_ = -1;
        if (!chooseDir()) continue;
        markCell(x, y, z);
        pipeActive_ = true;
        pprog_ = pdrawn_ = 0;
        return;
      }
      resetPipes();
    }
  }

  void updatePipes(float dt) {
    if (!pipeActive_) {
      if (pipeSegs_ >= PIPE_LIMIT) resetPipes();
      spawnPipe();
      return;
    }
    pprog_ += dt * PIPE_SPEED;
    const float target = pprog_ < 1 ? pprog_ : 1;
    const float x0 = cellW(pc_[0]), y0 = cellW(pc_[1]), z0 = cellW(pc_[2]);
    for (float u = pdrawn_ + PIPE_STEP; u <= target + 1e-4f; u += PIPE_STEP) {
      drawBall(x0 + DIRS[pdir_][0] * u, y0 + DIRS[pdir_][1] * u, z0 + DIRS[pdir_][2] * u);
      pdrawn_ = u;
    }
    if (pprog_ >= 1) {
      for (int k = 0; k < 3; ++k) pc_[k] += DIRS[pdir_][k];
      ++pipeSegs_;
      pprog_ -= 1;
      pdrawn_ = 0;
      // Gelegentlich ein neues Rohr anfangen, sonst weiterwachsen
      if (pipeSegs_ >= PIPE_LIMIT || rng::chance(2) || !chooseDir()) pipeActive_ = false;
    }
  }

  // 3D-Rohre
  uint8_t pipeImg_[W * H];
  uint8_t pipeZ_[W * H];
  uint8_t pipeOcc_[PN * PN * PN];
  int pc_[3] = {0, 0, 0};
  int pdir_ = 0;
  int pipeHue_ = 0;
  int pipeSegs_ = 0;
  bool pipeActive_ = false;
  float pprog_ = 0, pdrawn_ = 0;
};

class TunnelDemo final : public ColorDemo {
 public:
  void begin() override { initTunnel(); updateTunnelPalette(0); }
  void update(float dt) override { tick(dt); updateTunnelPalette(dt); }
  void render(CrtBuffer& fb) override { renderTunnel(fb); }

 private:
  // ---------------------------------------------------------------- Tunnel
  // Klassischer Demo-Tunnel: pro Pixel vorberechnete Tiefe (1/Radius) und Winkel
  // adressieren eine Textur; Verschieben der Koordinaten = Flug durch die Röhre.
  // Das Fenster in die doppelt so großen Tabellen wandert -> der Tunnel schlängelt sich.
  static constexpr int TT = 2 * G;  // Tabellenkante (120er-Raster), Mitte bei G
  static constexpr int TEX = 128;

  void initTunnel() {
    if (tunReady_) return;
    for (int ty = 0; ty < TT; ++ty) {
      for (int tx = 0; tx < TT; ++tx) {
        const float dx = tx - G + 0.5f, dy = ty - G + 0.5f;
        const float r = sqrtf(dx * dx + dy * dy);
        const int i = ty * TT + tx;
        tunDist_[i] = (uint8_t)((int)(28.0f * TEX / (r + 1.0f)) & (TEX - 1));
        tunAng_[i] = (uint8_t)((int)(atan2f(dy, dx) / (2 * PI) * 256.0f) & 255);
        const int sh = (int)(r * 5.0f);
        tunShade_[i] = (uint8_t)(sh > 255 ? 255 : sh);
      }
    }
    for (int v = 0; v < TEX; ++v) {
      for (int u = 0; u < TEX; ++u) {
        const int c = ((u ^ v) & 63) * 2 + ((((u >> 4) ^ (v >> 4)) & 1) ? 110 : 20);
        tunTex_[v * TEX + u] = (uint8_t)(c > 254 ? 254 : c);
      }
    }
    tunReady_ = true;
  }

  void updateTunnelPalette(float) {
    // Farbverlauf schwarz -> Farbe -> weiß, Farbton wandert langsam
    uint8_t hue[3];
    hsv(0.55f + t_ / 120.0f, hue);
    for (int i = 0; i < 255; ++i) {
      const float f = i / 254.0f;
      uint8_t* c = pal_ + i * 3;
      for (int k = 0; k < 3; ++k) {
        c[k] = (uint8_t)(f < 0.65f ? hue[k] * f / 0.65f : hue[k] + (255 - hue[k]) * (f - 0.65f) / 0.35f);
      }
    }
    pal_[255 * 3] = pal_[255 * 3 + 1] = pal_[255 * 3 + 2] = 255;
  }

  void renderTunnel(CrtBuffer& fb) {
    const int move = (int)(t_ * 70);
    const int rot = (int)(t_ * 10);
    const int ox = G / 2 + (int)(G / 3 * sinf(t_ * 0.7f));
    const int oy = G / 2 + (int)(G / 3 * sinf(t_ * 0.9f + 1.0f));
    for (int y = 0; y < G; ++y) {
      const int row = (y + oy) * TT + ox;
      const uint8_t* dist = tunDist_ + row;
      const uint8_t* ang = tunAng_ + row;
      const uint8_t* shade = tunShade_ + row;
      uint8_t* o0 = fb.data + (y * 2) * W;
      uint8_t* o1 = o0 + W;
      for (int x = 0; x < G; ++x) {
        const int u = (ang[x] + rot) & (TEX - 1);
        const int v = (dist[x] + move) & (TEX - 1);
        const uint8_t c = (uint8_t)((tunTex_[v * TEX + u] * shade[x]) >> 8);
        o0[x * 2] = o0[x * 2 + 1] = o1[x * 2] = o1[x * 2 + 1] = c;
      }
    }
  }

  // Tunnel
  bool tunReady_ = false;
  uint8_t tunDist_[TT * TT];
  uint8_t tunAng_[TT * TT];
  uint8_t tunShade_[TT * TT];
  uint8_t tunTex_[TEX * TEX];
};

class LavaDemo final : public ColorDemo {
 public:
  void begin() override { initLava(); setLavaPalette(); }
  void update(float dt) override { tick(dt); }
  void render(CrtBuffer& fb) override { renderLava(fb); }

 private:
  // ---------------------------------------------------------------- Lavalampe
  // Metaballs: Feld = Summe R²/d² aller Blasen, Schwelle ergibt weiche Kanten.
  // 1/d² kommt aus einer Tabelle (d² geviertelt, passt in den Cache).
  static constexpr int BALLS = 6;
  static constexpr int D2Q = (2 * G * G) / 4 + 1;  // Tabellengröße für d²/4

  struct Ball {
    float px, ax, fx, phx;  // x = px + ax*sin(fx*t + phx)
    float py, ay, fy, phy;
    int r2;
  };

  void initLava() {
    if (!lavaReady_) {
      for (int q = 0; q < D2Q; ++q) {
        const uint32_t v = (1u << 20) / (uint32_t)(q * 4 + 1);
        lavaInv_[q] = (uint16_t)(v > 65535 ? 65535 : v);
      }
      lavaReady_ = true;
    }
    for (int i = 0; i < BALLS; ++i) {
      Ball& b = balls_[i];
      b.px = rng::uniform(30, 90);
      b.ax = rng::uniform(8, 22);
      b.fx = rng::uniform(0.12f, 0.3f);
      b.phx = rng::uniform(0, 2 * PI);
      b.py = 60;
      b.ay = rng::uniform(32, 48);
      b.fy = rng::uniform(0.07f, 0.18f);
      b.phy = rng::uniform(0, 2 * PI);
      const int r = rng::range(11, 17);
      b.r2 = r * r;
    }
  }

  void setLavaPalette() {
    // 0..74 dunkles Violett -> Dunkelrot, 74..174 Rot -> Orange, 174..254 -> Hellgelb
    auto lerp = [](const uint8_t* a, const uint8_t* b, float f, uint8_t* out) {
      for (int k = 0; k < 3; ++k) out[k] = (uint8_t)(a[k] + (b[k] - a[k]) * f);
    };
    const uint8_t c0[3] = {18, 0, 34}, c1[3] = {110, 8, 40}, c2[3] = {235, 50, 10}, c3[3] = {255, 150, 20},
                  c4[3] = {255, 240, 150};
    for (int i = 0; i < 255; ++i) {
      uint8_t* c = pal_ + i * 3;
      if (i < 74) lerp(c0, c1, i / 74.0f, c);
      else if (i < 174) lerp(c2, c3, (i - 74) / 100.0f, c);
      else lerp(c3, c4, (i - 174) / 80.0f, c);
    }
    pal_[255 * 3] = pal_[255 * 3 + 1] = pal_[255 * 3 + 2] = 255;
  }

  // Feld an einem Gitterpunkt (120er-Koordinaten)
  uint32_t lavaField(int x, int y, const int* bx, const int* by) const {
    uint32_t f = 0;
    for (int i = 0; i < BALLS; ++i) {
      const int dx = x - bx[i], dy = y - by[i];
      int q = (dx * dx + dy * dy) >> 2;
      if (q >= D2Q) q = D2Q - 1;
      f += ((uint32_t)balls_[i].r2 * lavaInv_[q]) >> 12;
    }
    return f > 65535 ? 65535 : f;
  }

  static uint8_t lavaIndex(uint32_t f, int warm) {
    if (f < 192) return (uint8_t)(f * 60 / 192 + warm);           // Hintergrund mit Schimmer
    if (f < 320) return (uint8_t)(74 + (f - 192) * 100 / 128);    // weiche Kante
    const uint32_t e = (f - 320) / 8;
    return (uint8_t)(174 + (e > 80 ? 80 : e));                    // heller Kern
  }

  void renderLava(CrtBuffer& fb) {
    int bx[BALLS], by[BALLS];
    for (int i = 0; i < BALLS; ++i) {
      const Ball& b = balls_[i];
      bx[i] = (int)(b.px + b.ax * sinf(b.fx * t_ + b.phx));
      by[i] = (int)(b.py + b.ay * sinf(b.fy * t_ + b.phy));
    }
    // Das Feld ist glatt: nur jeden zweiten Punkt berechnen (61x61), dazwischen
    // bilinear interpolieren. Spart drei Viertel der teuren Summen.
    constexpr int GS = G / 2 + 1;
    for (int gy = 0; gy < GS; ++gy)
      for (int gx = 0; gx < GS; ++gx) lavaGrid_[gy * GS + gx] = (uint16_t)lavaField(gx * 2, gy * 2, bx, by);

    for (int y = 0; y < G; ++y) {
      const int gy = y >> 1;
      const bool oddY = y & 1;
      const uint16_t* r0 = lavaGrid_ + gy * GS;
      const uint16_t* r1 = r0 + GS;
      uint8_t* o0 = fb.data + (y * 2) * W;
      uint8_t* o1 = o0 + W;
      const int warm = y / 6;  // unten etwas wärmer, wie über der Lampe
      for (int x = 0; x < G; ++x) {
        const int gx = x >> 1;
        uint32_t f;
        if (!(x & 1)) {
          f = oddY ? (r0[gx] + r1[gx]) >> 1 : r0[gx];
        } else {
          f = oddY ? (r0[gx] + r0[gx + 1] + r1[gx] + r1[gx + 1]) >> 2 : (r0[gx] + r0[gx + 1]) >> 1;
        }
        const uint8_t c = lavaIndex(f, warm);
        o0[x * 2] = o0[x * 2 + 1] = o1[x * 2] = o1[x * 2 + 1] = c;
      }
    }
  }

  // Lavalampe
  bool lavaReady_ = false;
  uint16_t lavaInv_[D2Q];
  uint16_t lavaGrid_[(G / 2 + 1) * (G / 2 + 1)];
  Ball balls_[BALLS];
};

class FireDemo final : public ColorDemo {
 public:
  void begin() override {
    setFirePalette();
    for (int y = 0; y < G; ++y)
      for (int x = 0; x < G; ++x)
        heat_[y * FW + x] = std::clamp((y - 44) * 3 + rng::range(-25, 25), 0, 235);
  }
  void update(float) override { updateFire(); }
  void render(CrtBuffer& fb) override { renderFire(fb); }

 private:
  void setFirePalette() {
    for (int i = 0; i < 255; ++i) {
      uint8_t* c = pal_ + i * 3;
      if (i < 85) {            // schwarz -> rot
        c[0] = i * 3; c[1] = 0; c[2] = 0;
      } else if (i < 170) {    // rot -> gelb
        c[0] = 255; c[1] = (i - 85) * 3; c[2] = 0;
      } else {                 // gelb -> weiß
        c[0] = 255; c[1] = 255; c[2] = (i - 170) * 3;
      }
    }
    pal_[255 * 3] = pal_[255 * 3 + 1] = pal_[255 * 3 + 2] = 255;
  }

  // Feuer: unten Glut, nach oben gemittelt und abgekühlt (Demoszenen-Klassiker)
  static constexpr int FW = G;
  static constexpr int FH = G + 2;
  void updateFire() {
    uint8_t* h = heat_;
    // Glutzeilen ganz unten (außerhalb des sichtbaren Bereichs)
    for (int r = G; r < FH; ++r) {
      for (int x = 0; x < FW; ++x) {
        const uint32_t n = rng::next();
        h[r * FW + x] = (n & 0xFF) > 110 ? 255 : (uint8_t)((n >> 8) & 0x7F);
      }
    }
    for (int y = 0; y < G; ++y) {
      const uint8_t* b1 = h + (y + 1) * FW;
      const uint8_t* b2 = h + (y + 2) * FW;
      uint8_t* row = h + y * FW;
      uint32_t n = rng::next();
      for (int x = 0; x < FW; ++x) {
        const int xl = x > 0 ? x - 1 : x, xr = x < FW - 1 ? x + 1 : x;
        int v = (b1[xl] + b1[x] + b1[xr] + b2[x]) >> 2;
        // leicht zufälliges Abkühlen: Flammenzungen
        v -= 1 + (int)(n & 3);
        n >>= 2;
        if ((x & 15) == 15) n = rng::next();  // 16 Pixel je Zufallswert
        row[x] = v > 0 ? (uint8_t)v : 0;
      }
    }
  }
  void renderFire(CrtBuffer& fb) {
    for (int y = 0; y < G; ++y) {
      const uint8_t* src = heat_ + y * FW;
      uint8_t* o0 = fb.data + (y * 2) * W;
      uint8_t* o1 = o0 + W;
      for (int x = 0; x < G; ++x) {
        const uint8_t v = src[x] > 254 ? 254 : src[x];
        o0[x * 2] = o0[x * 2 + 1] = o1[x * 2] = o1[x * 2 + 1] = v;
      }
    }
  }

  uint8_t heat_[FW * FH]{};
};

class PlasmaDemo final : public ColorDemo {
 public:
  void begin() override {
      for (int i = 0; i < 256; ++i) sinTab_[i] = (int8_t)lroundf(127 * sinf(2 * PI * i / 256));
      for (int y = 0; y < G; ++y) {
        for (int x = 0; x < G; ++x) {
          const float dx = x * 2 - 120.0f, dy = y * 2 - 120.0f;
          radial_[y * G + x] = (uint8_t)((int)(sqrtf(dx * dx + dy * dy) * 2.2f) & 255);
        }
      }
    setRainbowPalette(0, false);
  }
  void update(float dt) override { tick(dt); updatePlasmaPalette(dt); }
  void render(CrtBuffer& fb) override { renderPlasma(fb); }

 private:
  void setRainbowPalette(float shift, bool blackZero) {
    for (int i = 0; i < 255; ++i) hsv(i / 255.0f + shift, pal_ + i * 3);
    if (blackZero) pal_[0] = pal_[1] = pal_[2] = 0;
    pal_[255 * 3] = pal_[255 * 3 + 1] = pal_[255 * 3 + 2] = 255;
  }

  // Plasma: überlagerte Sinusmuster, Bewegung plus rotierende Regenbogenpalette
  void updatePlasmaPalette(float dt) {
    plasmaShift_ = fmodf(plasmaShift_ + dt * 0.12f, 1.0f);
    setRainbowPalette(plasmaShift_, false);
  }
  void renderPlasma(CrtBuffer& fb) {
    const int t = (int)(t_ * 60);
    const int t1 = t, t2 = t * 2, t3 = 255 - t, t4 = t * 3;
    for (int y = 0; y < G; ++y) {
      const int sy = sinTab_[(y * 4 + t2) & 255];
      const uint8_t* rad = radial_ + y * G;
      uint8_t* o0 = fb.data + (y * 2) * W;
      uint8_t* o1 = o0 + W;
      for (int x = 0; x < G; ++x) {
        const int v = sinTab_[(x * 6 + t1) & 255] + sy + sinTab_[((x + y) * 4 + t3) & 255] + sinTab_[(rad[x] + t4) & 255];
        const uint8_t c = (uint8_t)((v >> 2) + 127);  // -508..508 -> 0..254
        o0[x * 2] = o0[x * 2 + 1] = o1[x * 2] = o1[x * 2 + 1] = c;
      }
    }
  }

  int8_t sinTab_[256];
  uint8_t radial_[G * G];
  float plasmaShift_ = 0;
};

class TrailsDemo final : public ColorDemo {
 public:
  void begin() override { initMystify(); for (int i = 0; i < TRAIL; ++i) updateMystify(1.0f / 14); }
  void update(float dt) override { updateMystify(dt); }
  void render(CrtBuffer& fb) override { fb.overwrite = true; renderMystify(fb); fb.overwrite = false; }

 private:
  // Mystify: zwei Vielecke mit springenden Ecken und Spur aus früheren Positionen
  static constexpr int POLYS = 2;
  static constexpr int VERTS = 4;
  static constexpr int TRAIL = 14;
  struct Poly {
    float x[VERTS], y[VERTS], vx[VERTS], vy[VERTS];
    int16_t hx[TRAIL][VERTS], hy[TRAIL][VERTS];
    int histCount, histPos;
    float hue;
  };
  void initMystify() {
    for (int p = 0; p < POLYS; ++p) {
      Poly& P = polys_[p];
      for (int v = 0; v < VERTS; ++v) {
        P.x[v] = rng::uniform(10, 230);
        P.y[v] = rng::uniform(10, 230);
        P.vx[v] = rng::uniform(35, 85) * (rng::next() & 1 ? 1 : -1);
        P.vy[v] = rng::uniform(35, 85) * (rng::next() & 1 ? 1 : -1);
      }
      P.histCount = 0;
      P.histPos = 0;
      P.hue = p * 0.5f;
    }
    trailAcc_ = 0;
  }
  void updateMystify(float dt) {
    trailAcc_ += dt;
    const bool snap = trailAcc_ >= 1.0f / 14;
    if (snap) trailAcc_ = fmodf(trailAcc_, 1.0f / 14);
    for (int p = 0; p < POLYS; ++p) {
      Poly& P = polys_[p];
      for (int v = 0; v < VERTS; ++v) {
        P.x[v] += P.vx[v] * dt;
        P.y[v] += P.vy[v] * dt;
        if (P.x[v] < 1) { P.x[v] = 1; P.vx[v] = fabsf(P.vx[v]); }
        if (P.x[v] > W - 2) { P.x[v] = W - 2; P.vx[v] = -fabsf(P.vx[v]); }
        if (P.y[v] < 1) { P.y[v] = 1; P.vy[v] = fabsf(P.vy[v]); }
        if (P.y[v] > H - 2) { P.y[v] = H - 2; P.vy[v] = -fabsf(P.vy[v]); }
      }
      P.hue = fmodf(P.hue + dt * 0.05f, 1.0f);
      if (snap) {
        for (int v = 0; v < VERTS; ++v) {
          P.hx[P.histPos][v] = (int16_t)P.x[v];
          P.hy[P.histPos][v] = (int16_t)P.y[v];
        }
        P.histPos = (P.histPos + 1) % TRAIL;
        if (P.histCount < TRAIL) ++P.histCount;
      }
    }
  }
  void renderMystify(CrtBuffer& fb) {
    fb.clear(0);
    for (int p = 0; p < POLYS; ++p) {
      const Poly& P = polys_[p];
      for (int k = P.histCount - 1; k >= 0; --k) {
        const uint8_t col = 1 + p * TRAIL + k;
        uint8_t* rgb = pal_ + col * 3;
        hsv(P.hue + 0.016f * k, rgb);
        for (int c = 0; c < 3; ++c)
          rgb[c] = (rgb[c] * (TRAIL - k) / TRAIL) + (255 - rgb[c]) * (k == 0 ? 45 : 12) / 100;
        const int i = (P.histPos - 1 - k + TRAIL) % TRAIL;
        for (int v = 0; v < VERTS; ++v) {
          const int w = (v + 1) % VERTS;
          fb.line(P.hx[i][v], P.hy[i][v], P.hx[i][w], P.hy[i][w], col);
        }
      }
    }
  }

  Poly polys_[POLYS];
  float trailAcc_ = 0;
};

}  // namespace

Mode* createPipesMode() { return make_mode<PipesDemo>(); }
Mode* createTunnelMode() { return make_mode<TunnelDemo>(); }
Mode* createLavaMode() { return make_mode<LavaDemo>(); }
Mode* createFireMode() { return make_mode<FireDemo>(); }
Mode* createPlasmaMode() { return make_mode<PlasmaDemo>(); }
Mode* createTrailsMode() { return make_mode<TrailsDemo>(); }

}  // namespace esphome::retro_crt
