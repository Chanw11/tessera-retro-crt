#include "modes.h"

namespace esphome::retro_crt {
namespace {

struct Point { int x, y; };
struct RGB { int r, g, b; };

class Neon : public Mode {
 public:
  const uint8_t* palette() const override { return colors_; }
  uint8_t decay() const override { return 0; }
  void begin() override {
    for (int i = 0; i < 1024; ++i) wave_[i] = std::sin(i * (2 * PI / 1024));
    set_palette(0);
  }
  void update(float dt) override {
    time_ += dt;
    // Periodic motion uses integer harmonics of the base angle.
    if (time_ >= 40 * PI) time_ -= 40 * PI;
    set_palette(static_cast<int>(time_ * (512 / PI)) / 8);
  }

 protected:
  float wave(int phase) const { return wave_[phase & 1023]; }
  float cosine(int phase) const { return wave(phase + 256); }
  static void segment(CrtBuffer& f, Point a, Point b, uint8_t color) {
    f.line(a.x, a.y, b.x, b.y, color);
  }
  static uint8_t ink(int hue, int level = 6) {
    return 1 + (hue & 31) * 7 + level;
  }
  void set_palette(int phase) {
    constexpr RGB stops[] = {{255,40,115}, {255,115,12}, {255,236,42}, {44,255,130},
                             {0,226,255}, {51,101,255}, {134,46,255}, {255,40,233}, {255,40,115}};
    for (int h = 0; h < 32; ++h) {
      const int x = (h * 8 + phase) & 255;
      const RGB a = stops[x >> 5], b = stops[(x >> 5) + 1];
      int t = x & 31;
      const int rgb[] = {(a.r * (32 - t) + b.r * t) / 32, (a.g * (32 - t) + b.g * t) / 32,
                         (a.b * (32 - t) + b.b * t) / 32};
      constexpr int gain[] = {39, 70, 113, 159, 209, 255, 255};
      for (int l = 0; l <= 6; ++l)
        for (int c = 0; c < 3; ++c)
          colors_[ink(h, l) * 3 + c] = l == 6 ? (rgb[c] + 255) / 2 : gain[l] * rgb[c] / 255;
    }
    colors_[2] = 9;
  }
  float time_ = 0;

 private:
  float wave_[1024]{};
  uint8_t colors_[768]{};
};

class Spiro final : public Neon {
 public:
  void render(CrtBuffer& f) override {
    f.overwrite = true;
    const int phase = static_cast<int>(time_ * (512 / PI));
    const float a = 61 + 13 * wave(phase / 2);
    const float b = 102 - a;
    for (int layer = 14; layer >= 0; --layer) {
      const int rot = phase / 5 - layer * 6;
      const int bend = phase - layer * 29;
      Point prev{};
      for (int i = 0; i <= 384; ++i) {
        const int t = i * 1024 / 384;
        const int u = t * 3 + rot, v = -t * 5 + bend, w = t * 11 - bend;
        Point p{120 + static_cast<int>(a * cosine(u) + b * cosine(v) + 11 * cosine(w)),
                120 + static_cast<int>(a * wave(u) + b * wave(v) + 11 * wave(w))};
        if (i) segment(f, prev, p, ink(t / 16 + layer, (14 - layer) * 6 / 14));
        prev = p;
      }
    }
    f.overwrite = false;
  }
};

class Prism final : public Neon {
 public:
  void render(CrtBuffer& f) override {
    // Two counter-rotating bands. Interpolate across each strip and order by
    // depth per column so the folds pass in front of and behind each other.
    const int phase = static_cast<int>(time_ * (512 / PI));
    for (int x = 0; x < 240; ++x) {
      const int roll = phase + 4 * x + static_cast<int>(96 * wave(phase / 2 + x * 6));
      const int center = 120 + static_cast<int>(32 * wave(x * 3 - phase));
      const int back = cosine(roll) > 0 ? 1 : 0;
      for (int i = 0; i < 2; ++i) {
        const int band = back ^ i;
        const int a = roll + 512 * band;
        const int y = center + static_cast<int>(52 * wave(a));
        const int half = 3 + static_cast<int>(29 * std::abs(cosine(a + phase / 2 + 3 * x)));
        for (int dy = -half; dy <= half; ++dy) {
          int u = (dy + half) * 64 / (2 * half);
          const int shine = std::abs(u - 17 - static_cast<int>(8 * wave(a)));
          const int light = (u == 0 || u == 64) ? 6 : std::max(1, (i ? 6 : 4) - shine / 5);
          f.set(x, y + dy, ink(13 * band + x / 10 + u / 10, light));
        }
      }
    }
  }
};

class Kaleido final : public Neon {
 public:
  void render(CrtBuffer& f) override {
    f.overwrite = true;
    const int phase = static_cast<int>(time_ * (512 / PI));
    // Eight mirrored wedges. Trace each leaf from its inner point through
    // a moving pair of shoulders, out to the tip and back to the centre.
    for (int ring = 0; ring < 3; ++ring) {
      for (int layer = 12; layer >= 0; --layer) {
        const int t = phase - layer * 14 + ring * 341;
        const int offset = (ring & 1 ? -phase : phase) / 10 + ring * 64 + layer;
        const float inner = 9 + 7 * wave(t);
        const float outer = 94 + 19 * cosine(t / 2 + 319 * ring) - layer * 2;
        const float shoulder = 51 + 26 * wave(t + 61);
        const int spread = 39 + static_cast<int>(24 * cosine(t));
        const int level = (12 - layer) / 2;
        for (int n = 0; n < 8; ++n) {
          const int angle = offset + n * 128;
          auto radial = [&](float radius, int a) {
            return Point{120 + static_cast<int>(radius * cosine(a)), 120 + static_cast<int>(radius * wave(a))};
          };
          const Point root = radial(inner, angle), tip = radial(outer, angle);
          for (int side : {-1, 1}) {
            const Point joint = radial(shoulder, angle + side * spread);
            segment(f, root, joint, ink(11 * ring + layer / 2, level));
            segment(f, joint, tip, ink(11 * ring + 3 + layer / 2, level));
          }
        }
      }
    }
    f.overwrite = false;
  }
};

class Vortex final : public Neon {
 public:
  void render(CrtBuffer& f) override {
    f.overwrite = true;
    const int phase = static_cast<int>(time_ * (512 / PI));
    const float progress = std::fmod(time_ * (20 / PI), 1.0f);
    Point prior[6]{};
    for (int ring = 0; ring < 42; ++ring) {
      const float s = (ring + progress) / 42;
      const float radius = 4 + 237 * s * s;
      const int angle = phase / 2 + static_cast<int>(440 * s + 85 * wave(static_cast<int>(890 * s) - phase));
      const float cx = 120 + 47 * (1 - s) * wave(phase / 2 + static_cast<int>(s * 720));
      const float cy = 120 + 45 * (1 - s) * cosine(phase + static_cast<int>(s * 400));
      Point points[6];
      for (int i = 0; i < 6; ++i) {
        const int a = angle + i * 1024 / 6;
        points[i] = {static_cast<int>(cx + radius * cosine(a)), static_cast<int>(cy + radius * wave(a))};
      }
      for (int i = 0; i < 6; ++i) {
        const int hue = i * 5 + static_cast<int>(s * 36);
        if (ring) segment(f, prior[i], points[i], ink(hue, 2));
        segment(f, points[i], points[(i + 1) % 6], ink(hue, std::min(6, ring / 3)));
        prior[i] = points[i];
      }
    }
    f.overwrite = false;
  }
};
}  // namespace

Mode* createSpiroMode() { return make_mode<Spiro>(); }
Mode* createPrismMode() { return make_mode<Prism>(); }
Mode* createKaleidoMode() { return make_mode<Kaleido>(); }
Mode* createVortexMode() { return make_mode<Vortex>(); }
}  // namespace esphome::retro_crt
