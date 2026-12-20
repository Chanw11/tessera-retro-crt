// Adapted from ESP32 CRT Monitor by chrismaddahl. See LICENSE.
// Oszilloskop: Lissajous-Figuren x = A·sin(a·t + δ), y = B·sin(b·t) als Linienzug,
// Frequenzverhältnisse wechseln langsam, δ driftet (Figur "dreht" sich). Der Strahl
// ist dort heller, wo er langsam läuft (Intensität ~ 1/Geschwindigkeit).
// Zwischendurch Y-T-Betrieb mit Sinus/Rechteck/Sägezahn/Dreieck.
#include <math.h>

#include "modes.h"
#include "rng.h"

namespace esphome::retro_crt {

namespace {

struct Ratio {
  uint8_t a, b;
};
const Ratio RATIOS[] = {{1, 2}, {2, 3}, {3, 4}, {5, 4}, {3, 2}, {1, 3}, {4, 5}, {5, 6}, {3, 5}, {2, 1}};
constexpr int NUM_RATIOS = sizeof(RATIOS) / sizeof(RATIOS[0]);

constexpr float FIGURE_TIME = 11.0f;
constexpr float FADE = 0.7f;
constexpr int POINTS = 420;
constexpr float AMP = 100.0f;
constexpr float SWEEP_TIME = 0.55f;   // Y-T: Zeit für eine Bildbreite

enum class Wave : uint8_t { Sine, Square, Saw, Triangle };
const char* const WAVE_NAMES[] = {"SINE", "SQUARE", "SAW", "TRIANGLE"};

inline float frand(float lo, float hi) { return rng::uniform(lo, hi); }

float wave(Wave w, float ph) {  // ph in Perioden
  const float f = ph - floorf(ph);
  switch (w) {
    case Wave::Square: return f < 0.5f ? 0.8f : -0.8f;
    case Wave::Saw: return 1.6f * f - 0.8f;
    case Wave::Triangle: return f < 0.5f ? (3.2f * f - 0.8f) : (2.4f - 3.2f * f);
    default: return 0.8f * sinf(2 * PI * f);
  }
}

class ScopeMode : public Mode {
 public:
  uint8_t decay() const override { return yt_ ? 236 : 205; }

  void begin() override {
    figure_ = rng::next() % NUM_RATIOS;
    count_ = 0;
    startFigure();
  }

  void update(float dt) override {
    t_ += dt;
    delta_ += dt * 0.35f;
    if (t_ >= FIGURE_TIME) {
      figure_ = (figure_ + 1 + rng::next() % 3) % NUM_RATIOS;
      startFigure();
    }
    if (yt_) {
      prevBeam_ = beam_;
      beam_ += dt / SWEEP_TIME;
    }
  }

  void render(CrtBuffer& fb) override {
    drawGrid(fb);
    // Amplitude ein-/ausblenden beim Wechsel
    float env = 1.0f;
    if (t_ < FADE) env = t_ / FADE;
    if (t_ > FIGURE_TIME - FADE) env = (FIGURE_TIME - t_) / FADE;
    env = std::clamp(env, 0.0f, 1.0f);

    char hud[24];
    if (yt_) {
      renderYT(fb, env);
      snprintf(hud, sizeof(hud), "CH1 %s", WAVE_NAMES[(int)wave_]);
      fb.text(4, 230, hud, 90);
      fb.text(170, 230, "2V/DIV", 90);
    } else {
      renderLissajous(fb, env);
      const Ratio& r = RATIOS[figure_];
      snprintf(hud, sizeof(hud), "X-Y  %d:%d", r.a, r.b);
      fb.text(4, 230, hud, 90);
      fb.text(170, 230, "1V/DIV", 90);
    }
  }

 private:
  void startFigure() {
    t_ = (count_ == 0 ? FADE : 0);
    ++count_;
    yt_ = (count_ % 3 == 0);
    wave_ = (Wave)(rng::next() % 4);
    cycles_ = 2 + rng::next() % 3;
    beam_ = prevBeam_ = 0;
    delta_ = frand(0, 2 * PI);
  }

  void drawGrid(CrtBuffer& fb) {
    // 8x8 Kästchen à 30 px, gestrichelt; Mittelachsen mit Teilstrichen
    for (int i = 0; i <= 8; ++i) {
      const int p = std::min(i * 30, 239);
      fb.dashedH(0, 239, p, i == 4 ? 55 : 32, 1, 3);
      fb.dashedV(p, 0, 239, i == 4 ? 55 : 32, 1, 3);
    }
    for (int p = 0; p < 240; p += 6) {
      fb.vline(p, 118, 122, 60);
      fb.hline(118, 122, p, 60);
    }
  }

  void renderLissajous(CrtBuffer& fb, float env) {
    const Ratio& r = RATIOS[figure_];
    const float A = AMP * env, B = AMP * env;
    float px = 0, py = 0;
    for (int i = 0; i <= POINTS; ++i) {
      const float t = 2 * PI * i / POINTS;
      const float x = 120 + A * sinf(r.a * t + delta_);
      const float y = 120 + B * sinf(r.b * t);
      if (i > 0) {
        const float len = sqrtf((x - px) * (x - px) + (y - py) * (y - py));
        // langsamer Strahl = heller (kurze Segmente)
        const float v = std::clamp(255.0f * 3.4f / std::max(len, 0.5f), 172.0f, 255.0f);
        fb.lineSmooth(px, py, x, y, (uint8_t)v);
      }
      px = x;
      py = y;
    }
  }

  void renderYT(CrtBuffer& fb, float env) {
    // Strahl läuft von links nach rechts; bei Überlauf beginnt er links neu
    if (beam_ >= 1.0f) {
      sweep(fb, env, prevBeam_, 1);
      beam_ -= 1;
      prevBeam_ = 0;
    }
    sweep(fb, env, prevBeam_, beam_);
  }

  void sweep(CrtBuffer& fb, float env, float from, float to) {
    const int steps = std::max(2, (int)((to - from) * 240));
    float px = 0, py = 0;
    for (int i = 0; i <= steps; ++i) {
      const float b = from + (to - from) * i / steps;
      const float x = b * 239;
      const float y = 120 - AMP * env * wave(wave_, b * cycles_ + delta_ * 0.05f);
      if (i > 0) {
        const float len = sqrtf((x - px) * (x - px) + (y - py) * (y - py));
        const float v = std::clamp(255.0f * 1.2f / std::max(len, 0.5f), 142.0f, 255.0f);
        fb.lineSmooth(px, py, x, y, (uint8_t)v);
      }
      px = x;
      py = y;
    }
  }

  int figure_ = 0;
  int count_ = 0;
  float t_ = 0;
  float delta_ = 0;
  bool yt_ = false;
  Wave wave_ = Wave::Sine;
  int cycles_ = 3;
  float beam_ = 0, prevBeam_ = 0;
};

}  // namespace

Mode* createScopeMode() { return make_mode<ScopeMode>(); }

}  // namespace esphome::retro_crt
