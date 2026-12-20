#include "modes.h"
#include "rng.h"
#include "sky.h"

namespace esphome::retro_crt {
namespace {

constexpr void color(uint8_t* palette, uint8_t i, uint8_t r, uint8_t g, uint8_t b) {
  palette[i * 3] = r;
  palette[i * 3 + 1] = g;
  palette[i * 3 + 2] = b;
}

class ColorMode : public Mode {
 public:
  uint8_t decay() const override { return 0; }
  const uint8_t* palette() const override { return colors_; }

 protected:
  uint8_t colors_[768]{};
};

class DesktopMode final : public ColorMode {
 public:
  void begin() override {
    // Teal wallpaper, silver bevels and an electric blue active window.
    constexpr uint8_t swatches[][3] = {
      {9,14,29}, {0,132,133}, {5,82,91}, {200,204,212}, {13,43,149},
      {110,117,135}, {255,255,255}, {244,181,39}, {255,233,115}, {21,46,64},
      {71,254,198}, {46,182,250}, {255,83,97}, {16,125,217}, {38,76,95}
    };
    std::memcpy(colors_, swatches, sizeof(swatches));
  }

  void set_clock(const ClockTime& clock) override { clock_ = clock; }
  void update(float dt) override { elapsed_ = std::fmod(elapsed_ + dt, 36.0f); }

  void render(CrtBuffer& f) override {
    f.overwrite = true;
    f.clear(1);
    // Hand-drawn desktop shortcuts.
    bevel(f, 14, 13, 25, 20);
    f.clearRect(17, 16, 19, 13, 0);
    f.clearRect(18, 17, 17, 10, 13);
    f.line(19, 25, 24, 20, 11);
    f.line(24, 20, 29, 25, 11);
    f.fillRect(22, 33, 9, 2, 5);
    bevel(f, 16, 35, 21, 4);
    f.text(7, 43, "Relay", 6);
    f.fillRect(13, 67, 10, 4, 8);
    f.fillRect(13, 70, 27, 15, 7);
    f.rect(13, 70, 27, 15, 0);
    f.fillRect(14, 71, 24, 3, 6);
    f.fillRect(14, 74, 25, 10, 8);
    f.text(11, 90, "Apps", 6);

    const int drift = static_cast<int>(5 * std::sin(elapsed_ * PI / 18));
    const int left = 61 + drift, top = 12 + drift;
    panel(f, left, top, 153, 104, "Samples", false);
    f.text(left + 8, top + 23, "File  Edit  View", 0);
    f.clearRect(left + 6, top + 35, 141, 62, 6);
    f.rect(left + 6, top + 35, 141, 62, 5);
    constexpr const char* names[] = {"Pulse.wav", "Glass.wav", "Orbit.wav"};
    const int selected = static_cast<int>(elapsed_ / 4) % 3;
    for (int i = 0; i < 3; ++i) {
      const int y = top + 43 + i * 18;
      for (int j = 0; j < 6; ++j) {
        const int h = (j * 7 + i * 3) % 5;
        f.vline(left + 13 + 2 * j, y + 3 - h, y + 3 + h, 13);
      }
      if (i == selected) f.clearRect(left + 29, y - 3, 79, 14, 4);
      f.text(left + 33, y, names[i], i == selected ? 6 : 0);
    }

    const int x = 12 - drift, y = 111 + drift;
    panel(f, x, y, 179, 96, "Signal Lab", true);
    f.clearRect(x + 6, y + 22, 167, 50, 9);
    for (int j = 0; j < 27; ++j) {
      const float value = 0.5f + 0.26f * std::sin(j * 0.31f + elapsed_ * 4) +
                          0.18f * std::sin(j * 0.78f - elapsed_ * 6) + 0.06f * std::cos(elapsed_ * 11 + j);
      for (int k = 0; k < 1 + static_cast<int>(value * 14); ++k)
        f.fillRect(x + 9 + j * 6, y + 68 - k * 3, 5, 2, k > 11 ? 12 : k > 8 ? 8 : 10);
    }
    bevel(f, x + 6, y + 76, 19, 14);
    for (int i = 0; i < 5; ++i) f.vline(x + 13 + i, y + 79 + i, y + 87 - i, 0);
    f.text(x + 31, y + 80, names[selected], 0);
    f.hline(x + 111, x + 166, y + 83, 5);
    bevel(f, x + 109 + static_cast<int>(std::fmod(elapsed_, 4.0f) * 13), y + 77, 7, 12);

    f.clearRect(0, 216, 240, 24, 3);
    f.hline(0, 239, 216, 6);
    bevel(f, 3, 219, 56, 19);
    f.fillRect(9, 224, 8, 8, 4);
    f.fillRect(12, 221, 2, 14, 11);
    f.fillRect(6, 227, 14, 2, 11);
    f.text(23, 225, "Menu", 0);
    bevel(f, 64, 219, 96, 19);
    f.text(72, 225, "Signal Lab", 0);
    f.rect(167, 219, 70, 19, 5);
    draw_sky(f, 178, 228, clock_.sky, 4, 3);
    char time[16] = "--:--";
    if (clock_.year) std::snprintf(time, sizeof(time), "%02d:%02d", clock_.hour, clock_.minute);
    f.text(191, 225, time, 0);

    // The pointer moves to the next file before the selection changes.
    const float phase = std::fmod(elapsed_, 4.0f);
    const float slide = std::max(0.f, (phase - 3.1f) / 0.9f);
    const int px = left + 109 + static_cast<int>(6 * std::sin(elapsed_ * PI / 2));
    const int py = top + 46 + static_cast<int>(18 * (selected + (selected == 2 ? -2 : 1) * slide * slide * (3 - 2 * slide)));
    for (int i = 0; i <= 10; ++i) {
      f.hline(px, px + i, py + i, 0);
      if (i > 1 && i < 10) f.hline(px + 1, px + i - 1, py + i, 6);
    }
    f.line(px + 4, py + 9, px + 7, py + 15, 0);
    f.line(px + 5, py + 9, px + 8, py + 15, 6);
    f.line(px + 6, py + 10, px + 9, py + 15, 0);
    f.overwrite = false;
  }

 private:
  static void bevel(CrtBuffer& f, int x, int y, int w, int h) {
    f.clearRect(x, y, w, h, 3);
    f.rect(x, y, w, h, 0);
    f.rect(x + 1, y + 1, w - 2, h - 2, 5);
    f.hline(x, x + w - 2, y, 6);
    f.vline(x, y, y + h - 2, 6);
    f.hline(x + 1, x + w - 3, y + 1, 3);
    f.vline(x + 1, y, y + h - 3, 3);
  }

  static void panel(CrtBuffer& f, int x, int y, int w, int h, const char* title, bool active) {
    f.clearRect(x + 3, y + 4, w, h, 2);
    bevel(f, x, y, w, h);
    f.clearRect(x + 3, y + 3, w - 6, 15, active ? 4 : 5);
    f.text(x + 8, y + 7, title, 6);
    bevel(f, x + w - 30, y + 5, 12, 11);
    f.hline(x + w - 27, x + w - 23, y + 12, 0);
    bevel(f, x + w - 16, y + 5, 12, 11);
    f.line(x + w - 13, y + 7, x + w - 8, y + 12, 0);
    f.line(x + w - 13, y + 12, x + w - 8, y + 7, 0);
  }

  ClockTime clock_{};
  float elapsed_ = 0;
};

class FlyingMode final : public ColorMode {
 public:
  void begin() override {
    color(colors_, 1, 97, 114, 197);
    color(colors_, 2, 215, 221, 247);
    color(colors_, 3, 245, 224, 175);
    color(colors_, 4, 109, 88, 58);
    color(colors_, 5, 38, 43, 65);
    color(colors_, 6, 93, 199, 202);
    color(colors_, 7, 215, 242, 227);
    color(colors_, 8, 243, 141, 68);
    color(colors_, 9, 117, 219, 242);
    for (auto& star : stars_) {
      star = {rng::uniform(0, 240), rng::uniform(0, 240), rng::range(1, 2)};
    }
    for (int i = 0; i < 6; ++i) {
      flights_[i] = {230.0f - 42 * i, 24.0f + 36 * i, 22.0f + 4 * i, i * 0.7f, i % 3 == 2};
    }
  }

  void update(float dt) override {
    time_ = std::fmod(time_ + dt, 60.0f);
    for (auto& star : stars_) {
      star.x = std::fmod(star.x + dt * (6 + 5 * star.shade), 240.0f);
    }
    for (auto& flight : flights_) {
      flight.x -= flight.speed * dt;
      flight.y += flight.speed * dt * 0.51f;
      if (flight.x > -42 && flight.y < 278) continue;
      flight.x = rng::uniform(76, 280);
      flight.y = flight.x >= 240 ? rng::uniform(-12, 166) : -32;
    }
  }

  void render(CrtBuffer& frame) override {
    frame.overwrite = true;
    for (const auto& star : stars_) frame.set(static_cast<int>(star.x), static_cast<int>(star.y), star.shade);
    for (const auto& flight : flights_) {
      const int x = static_cast<int>(flight.x);
      const int y = static_cast<int>(flight.y + 2 * std::sin(time_ * 4 + flight.phase));
      if (flight.toast) {
        frame.fillCircle(x - 4, y - 3, 7, 4);
        frame.fillCircle(x + 4, y - 3, 7, 4);
        frame.clearRect(x - 10, y - 3, 20, 14, 4);
        frame.clearRect(x - 7, y - 4, 14, 12, 3);
        frame.fillCircle(x - 4, y - 3, 5, 3);
        frame.fillCircle(x + 4, y - 3, 5, 3);
        frame.clearRect(x - 3, y - 1, 6, 4, 8);
        frame.set(x + 14, y + 1, 3);
        frame.set(x + 18, y - 3, 4);
        continue;
      }
      const int flare = static_cast<int>(3 * std::sin(time_ * 12 + flight.phase));
      frame.circle(x + 12, y - 3, 8, 7);  // kettle handle
      frame.fillCircle(x + 12, y - 3, 5, 0);
      frame.fillCircle(x, y, 12, 6);
      frame.fillCircle(x, y, 8, 9);
      frame.fillCircle(x - 4, y - 4, 3, 7);
      frame.fillCircle(x + 2, y + 1, 1, 5);
      frame.fillCircle(x - 5, y + 1, 1, 5);
      frame.clearRect(x - 9, y - 13, 18, 4, 5);
      frame.clearRect(x - 4, y - 16, 8, 3, 7);
      for (int i = 0; i < 4; ++i) frame.hline(x - 22 + i, x - 7, y - 8 + i, 7);
      frame.line(x - 7, y + 9, x + 9, y + 9, 5);
      frame.line(x + 9, y + 10, x + 23 + flare, y + 15, 8);
      frame.line(x + 10, y + 11, x + 18 + flare, y + 15, 3);
    }
    frame.overwrite = false;
  }

 private:
  struct Star { float x, y; int shade; };
  struct Flight { float x, y, speed, phase; bool toast; };
  Star stars_[84]{};
  Flight flights_[6]{};
  float time_ = 0;
};

}  // namespace

Mode* createDesktopMode() { return make_mode<DesktopMode>(); }
Mode* createFlyingMode() { return make_mode<FlyingMode>(); }

}  // namespace esphome::retro_crt
