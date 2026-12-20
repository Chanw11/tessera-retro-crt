// Adapted from ESP32 CRT Monitor by chrismaddahl. See LICENSE.
// Große Retro-Uhr: HH:MM als 7-Segment (mit schwach leuchtenden inaktiven Segmenten,
// VFD-Look) mit Datum und Sekunden. Gegen Einbrennen wandert
// das Bild langsam über den Schirm.
#include <math.h>

#include "modes.h"
#include "rng.h"
#include "sky.h"

namespace esphome::retro_crt {

namespace {

class ClockMode : public Mode {
 public:
  uint8_t decay() const override { return 0; }

  void begin() override { t_ = (rng::next() % 1000) * 0.7f; }
  void update(float dt) override { t_ += dt; }

  void render(CrtBuffer& fb) override {
    const ClockTime now = clock_;
    const bool valid = now.year > 0;

    // Einbrennschutz: langsame Lissajous-Wanderung (Perioden 5–7 Minuten)
    const int ox = (int)lroundf(12 * sinf(t_ * 2 * PI / 317.0f));
    const int oy = (int)lroundf(30 * sinf(t_ * 2 * PI / 431.0f + 1.0f));

    int hh = valid ? now.hour : -1;
    const int mm = valid ? now.minute : -1;
    const char* ampm = nullptr;
    if (valid && !now.hour24) {
      ampm = hh < 12 ? "AM" : "PM";
      hh %= 12;
      if (hh == 0) hh = 12;
    }
    const bool colonOn = !valid || fmodf(t_, 1.0f) < 0.5f;

    const int x0 = 20 + ox;
    const int y0 = 66 + oy;
    const int w = 40, h = 72, t = 7;
    const uint8_t on = 255, off = 22;
    auto digit = [&](int x, int d) { fb.seg7(x, y0, w, h, t, d, on, off); };
    const bool lead = valid && !now.hour24 && hh < 10;  // 12h: führende Null aus
    digit(x0, valid ? (lead ? -1 : hh / 10) : 10);
    digit(x0 + 48, valid ? hh % 10 : 10);
    digit(x0 + 112, valid ? mm / 10 : 10);
    digit(x0 + 160, valid ? mm % 10 : 10);
    const uint8_t cv = colonOn ? 255 : off;
    fb.fillRect(x0 + 97, y0 + 18, 6, 6, cv);
    fb.fillRect(x0 + 97, y0 + 46, 6, 6, cv);

    const int yb = y0 + 86;
    if (!valid) {
      fb.text(x0 - 4, yb, "Waiting for", 200);
      fb.text(x0 - 4, yb + 12, "Tessera clock", 200);
      return;
    }

    char date[24];
    snprintf(date, sizeof(date), "%04d-%02d-%02d", now.year, now.month, now.day);
    fb.text(x0, yb + 6, date, 216, 1, true);
    draw_sky(fb, x0 + 99, yb + 10, now.sky, 221, 0);
    for (int i = 0; i < 60; ++i)
      fb.fillRect(x0 + 1 + i * 3 + i / 3, y0 + 79, 2, 2, i <= now.second ? 180 : 38);
    if (ampm) fb.text(x0 + 184, y0 - 12, ampm, 180);

    const int sw = 14, sh = 24, st = 3;
    fb.seg7(x0 + 168, yb, sw, sh, st, now.second / 10, 230, 18);
    fb.seg7(x0 + 186, yb, sw, sh, st, now.second % 10, 230, 18);
  }

  void set_clock(const ClockTime& clock) override { clock_ = clock; }

 private:
  ClockTime clock_{};
  float t_ = 0;
};

}  // namespace

Mode* createClockMode() { return make_mode<ClockMode>(); }

}  // namespace esphome::retro_crt
