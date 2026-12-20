// Adapted from ESP32 CRT Monitor by chrismaddahl. See LICENSE.
// Conways Game of Life: 120x120 Zellen (2x2 px), zwei Bitfelder, Toroidal-Rand.
// Start mit Zufallssuppe oder bekannten Mustern. Stagnation (Stillstand oder kurzer
// Zyklus) wird per Hash erkannt. Tote Zellen glimmen durch die Nachleuchtfunktion.
#include "modes.h"
#include "rng.h"

namespace esphome::retro_crt {

namespace {

constexpr int GW = 120;
constexpr int GH = 120;
constexpr int BYTES = GW * GH / 8;
constexpr float GEN_TIME = 1.0f / 12;
constexpr int HASH_HISTORY = 24;
constexpr uint32_t MAX_GENERATIONS = 4000;

const char* const GLIDER_GUN[] = {
    "........................O...........",
    "......................O.O...........",
    "............OO......OO............OO",
    "...........O...O....OO............OO",
    "OO........O.....O...OO..............",
    "OO........O...O.OO....O.O...........",
    "..........O.....O.......O...........",
    "...........O...O....................",
    "............OO......................",
};
const char* const PULSAR[] = {
    "..OOO...OOO..", ".............", "O....O.O....O", "O....O.O....O", "O....O.O....O",
    "..OOO...OOO..", ".............", "..OOO...OOO..", "O....O.O....O", "O....O.O....O",
    "O....O.O....O", ".............", "..OOO...OOO..",
};
const char* const ACORN[] = {".O.....", "...O...", "OO..OOO"};
const char* const R_PENTOMINO[] = {".OO", "OO.", ".O."};

class LifeMode : public Mode {
 public:
  uint8_t decay() const override { return 205; }

  void begin() override { reseed(); }

  void update(float dt) override {
    if (restartIn_ > 0) {
      restartIn_ -= dt;
      if (restartIn_ <= 0) reseed();
      return;
    }
    acc_ += dt;
    while (acc_ >= GEN_TIME) {
      acc_ -= GEN_TIME;
      stepGeneration();
      if (restartIn_ > 0) break;
    }
  }

  void render(CrtBuffer& fb) override {
    const uint8_t* g = cur();
    for (int i = 0; i < GW * GH; ++i) {
      if (!(g[i >> 3] & (1 << (i & 7)))) continue;
      const int x = (i % GW) * 2, y = (i / GW) * 2;
      uint8_t* p = fb.data + y * CrtBuffer::W + x;
      p[0] = p[1] = p[CrtBuffer::W] = p[CrtBuffer::W + 1] = 255;
    }
    char buf[24];
    snprintf(buf, sizeof(buf), "GEN %lu", (unsigned long)gen_);
    fb.text(3, 230, buf, 70);
    if (restartIn_ > 0) fb.textCentered(112, stagnation_ ? "STAGNATION" : "RESTART", 230, 2, true);
  }

 private:
  uint8_t* cur() { return bits_[which_]; }
  uint8_t* nxt() { return bits_[which_ ^ 1]; }

  static inline int wrap(int v, int m) { return (v % m + m) % m; }
  static inline bool get(const uint8_t* g, int x, int y) {
    x = wrap(x, GW);
    y = wrap(y, GH);
    const int i = y * GW + x;
    return g[i >> 3] & (1 << (i & 7));
  }
  static inline void set(uint8_t* g, int x, int y, bool v) {
    x = wrap(x, GW);
    y = wrap(y, GH);
    const int i = y * GW + x;
    if (v) g[i >> 3] |= (1 << (i & 7));
    else g[i >> 3] &= ~(1 << (i & 7));
  }

  void place(const char* const* rows, int n, int ox, int oy) {
    for (int r = 0; r < n; ++r)
      for (int c = 0; rows[r][c]; ++c)
        if (rows[r][c] == 'O') set(cur(), ox + c, oy + r, true);
  }

  void reseed() {
    memset(bits_, 0, sizeof(bits_));
    which_ = 0;
    gen_ = 0;
    histCount_ = histPos_ = 0;
    restartIn_ = 0;
    stagnation_ = false;
    switch (rng::next() % 5) {
      case 0:
        place(GLIDER_GUN, 9, 10, 10);
        place(GLIDER_GUN, 9, 60, 50);
        place(PULSAR, 13, 24, 87);
        break;
      case 1:
        place(PULSAR, 13, 53, 53);
        place(ACORN, 3, 20, 90);
        break;
      case 2:
        for (int y = 15; y < GH; y += 42)
          for (int x = 12; x < GW; x += 41) place(ACORN, 3, x + rng::range(0, 8), y);
        break;
      case 3:
        for (int i = 0; i < 15; ++i)
          place(R_PENTOMINO, 3, rng::range(2, GW - 4), rng::range(2, GH - 4));
        break;
      default:
        for (int i = 0; i < BYTES; ++i) {
          uint8_t b = 0;
          for (int k = 0; k < 8; ++k)
            if (rng::next() % 100 < 28) b |= 1 << k;
          cur()[i] = b;
        }
        break;
    }
  }

  void stepGeneration() {
    // aktuelles Feld in ein Byte-Raster mit 1 Zelle Rand entpacken (Toroidal-Kopie)
    constexpr int PW = GW + 2;
    const uint8_t* g = cur();
    for (int y = 0; y < GH; ++y) {
      uint8_t* row = pad_ + (y + 1) * PW + 1;
      for (int x = 0; x < GW; ++x) {
        const int i = y * GW + x;
        row[x] = (g[i >> 3] >> (i & 7)) & 1;
      }
      row[-1] = row[GW - 1];
      row[GW] = row[0];
    }
    memcpy(pad_, pad_ + GH * PW, PW);                 // obere Randzeile = letzte Zeile
    memcpy(pad_ + (GH + 1) * PW, pad_ + PW, PW);      // untere Randzeile = erste Zeile

    uint8_t* n = nxt();
    memset(n, 0, BYTES);
    uint32_t pop = 0;
    for (int y = 0; y < GH; ++y) {
      const uint8_t* up = pad_ + y * PW;
      const uint8_t* mid = up + PW;
      const uint8_t* dn = mid + PW;
      for (int x = 0; x < GW; ++x) {
        const int cnt = up[x] + up[x + 1] + up[x + 2] + mid[x] + mid[x + 2] + dn[x] + dn[x + 1] + dn[x + 2];
        if (cnt == 3 || (cnt == 2 && mid[x + 1])) {
          const int i = y * GW + x;
          n[i >> 3] |= 1 << (i & 7);
          ++pop;
        }
      }
    }
    which_ ^= 1;
    ++gen_;

    // Stagnation: FNV-1a über das Feld, Vergleich mit den letzten N Generationen
    uint32_t h = 2166136261u;
    for (int i = 0; i < BYTES; ++i) h = (h ^ n[i]) * 16777619u;
    bool repeat = false;
    for (int i = 0; i < histCount_; ++i)
      if (hist_[i] == h) repeat = true;
    hist_[histPos_] = h;
    histPos_ = (histPos_ + 1) % HASH_HISTORY;
    if (histCount_ < HASH_HISTORY) ++histCount_;

    if (repeat || pop == 0 || gen_ >= MAX_GENERATIONS) {
      stagnation_ = repeat || pop == 0;
      restartIn_ = 3.0f;
    }
  }

  uint8_t bits_[2][BYTES];
  uint8_t pad_[(GW + 2) * (GH + 2)];
  int which_ = 0;
  uint32_t gen_ = 0;
  uint32_t hist_[HASH_HISTORY] = {};
  int histPos_ = 0;
  int histCount_ = 0;
  float acc_ = 0;
  float restartIn_ = 0;
  bool stagnation_ = false;
};

}  // namespace

Mode* createLifeMode() { return make_mode<LifeMode>(); }

}  // namespace esphome::retro_crt
