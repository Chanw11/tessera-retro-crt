// Adapted from ESP32 CRT Monitor by chrismaddahl. See LICENSE.
// Matrix-Regen: senkrechte Zeichenketten mit unterschiedlicher Geschwindigkeit, heller
// Kopf, verblassender Schweif. Zeichen im Schweif wechseln gelegentlich.
// Statt Katakana: gespiegelte Zeichen (wie im Film), Ziffern und Symbole.
#include "modes.h"
#include "rng.h"

namespace esphome::retro_crt {

namespace {

constexpr int COLS = 30;
constexpr int ROWS = 30;
constexpr int MAX_DROPS = 2;  // pro Spalte

// Zeichenvorrat (Codepoints); Buchstaben werden gespiegelt gezeichnet
const uint32_t CHARS[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'E', 'F', 'H',
                          'K', 'M', 'N', 'R', 'S', 'T', 'X', 'Z', ':', '=', '*', '+', '<', '>',
                          '|', '"', '.', 0xA5 /* ¥ */, 0xD8 /* Ø */, 0xE6 /* æ */, 0xDF /* ß */,
                          0xA7 /* § */, 0xB1 /* ± */, 0xF7 /* ÷ */};
constexpr int NUM_CHARS = sizeof(CHARS) / sizeof(CHARS[0]);

inline float frand(float lo, float hi) { return rng::uniform(lo, hi); }

struct Drop {
  float y = -1;      // Position des Kopfes in Zeilen
  float speed = 8;   // Zeilen pro Sekunde
  float fade = 1;    // Verblassen pro Sekunde (1 / Schweifdauer)
  float wait = 0;    // Wartezeit bis zum Start
  int lastRow = -1;
  bool active = false;
};

class MatrixMode : public Mode {
 public:
  uint8_t decay() const override { return 0; }

  void begin() override {
    for (int c = 0; c < COLS; ++c) {
      for (int r = 0; r < ROWS; ++r) {
        ch_[c][r] = randomChar();
        inten_[c][r] = 0;
        head_[c][r] = false;
      }
      for (int d = 0; d < MAX_DROPS; ++d) {
        drops_[c][d] = Drop();
        drops_[c][d].wait = frand(0, d == 0 ? 2.5f : 8.0f);
      }
    }
    // Enter with the rain already falling, even if standby is very short.
    for (int i = 0; i < 48; ++i) update(0.05f);
  }

  void update(float dt) override {
    for (int c = 0; c < COLS; ++c) {
      for (int r = 0; r < ROWS; ++r) head_[c][r] = false;
      for (int d = 0; d < MAX_DROPS; ++d) {
        Drop& dr = drops_[c][d];
        if (!dr.active) {
          dr.wait -= dt;
          if (dr.wait <= 0) spawn(dr);
          continue;
        }
        dr.y += dr.speed * dt;
        const int row = (int)dr.y;
        for (int r = dr.lastRow + 1; r <= row && r < ROWS; ++r) {
          if (r < 0) continue;
          ch_[c][r] = randomChar();
          inten_[c][r] = 1.0f;
        }
        dr.lastRow = row;
        if (row >= 0 && row < ROWS) head_[c][row] = true;
        if (row >= ROWS) {
          dr.active = false;
          dr.wait = frand(0.2f, 2.7f);
        }
      }
      // Schweif verblasst
      float fade = 0;
      for (int d = 0; d < MAX_DROPS; ++d) fade = std::max(fade, drops_[c][d].fade);
      for (int r = 0; r < ROWS; ++r) {
        float& v = inten_[c][r];
        if (v <= 0) continue;
        v -= fade * dt;
        if (v < 0) v = 0;
        // Zeichen im Schweif wechseln gelegentlich
        if (v > 0.05f && rng::next() % 1000 < 12) ch_[c][r] = randomChar();
      }
    }
  }

  void render(CrtBuffer& fb) override {
    for (int c = 0; c < COLS; ++c) {
      for (int r = 0; r < ROWS; ++r) {
        const float v = inten_[c][r];
        if (v <= 0.02f) continue;
        const uint32_t cp = ch_[c][r];
        const bool mirror = cp >= 'A' && cp <= 'Z';
        if (head_[c][r]) {
          fb.glyph(c * 8, r * 8, cp, 255, 1, true, mirror);
        } else {
          // quadratisch ausblenden wirkt natürlicher
          fb.glyph(c * 8, r * 8, cp, (uint8_t)(23 + 194 * v), 1, false, mirror);
        }
      }
    }
  }

 private:
  static uint32_t randomChar() { return CHARS[rng::next() % NUM_CHARS]; }

  void spawn(Drop& d) {
    d.active = true;
    d.y = -frand(0, 6);
    d.lastRow = (int)d.y - 1;
    d.speed = frand(6, 22);
    const float trail = frand(8, 26);   // Schweiflänge in Zeilen
    d.fade = d.speed / trail;
  }

  uint32_t ch_[COLS][ROWS];
  float inten_[COLS][ROWS];
  bool head_[COLS][ROWS];
  Drop drops_[COLS][MAX_DROPS];
};

}  // namespace

Mode* createMatrixMode() { return make_mode<MatrixMode>(); }

}  // namespace esphome::retro_crt
