// Adapted from ESP32 CRT Monitor by chrismaddahl. See LICENSE.
#include "modes.h"

namespace esphome::retro_crt {
namespace {

class BootMode final : public Mode {
 public:
  uint8_t decay() const override { return 0; }
  void begin() override { time_ = 0; }
  void update(float dt) override { time_ = std::fmod(time_ + dt, 12.0f); }

  void render(CrtBuffer& frame) override {
    frame.text(8, 9, "RETRO-TEK", 255, 3, true);
    frame.text(10, 36, "DISPLAY SYSTEMS", 158);
    frame.hline(8, 230, 52, 120);
    type(frame, 70, 0.2f, "VIDEO BIOS   REV 2.41");
    type(frame, 86, 0.65f, "RGB CONTROLLER    480 x 480");
    const float progress = std::clamp((time_ - 1.4f) / 2.0f, 0.0f, 1.0f);
    if (progress > 0) {
      char line[30];
      snprintf(line, sizeof(line), "MEMORY TEST  %04uK %s",
               static_cast<unsigned>(progress * 128) * 64, progress >= 1 ? "OK" : "");
      frame.text(10, 112, line, 228);
      frame.rect(10, 128, 220, 9, 130);
      frame.fillRect(12, 130, static_cast<int>(216 * progress), 5, 216);
    }
    type(frame, 154, 3.7f, "PHOSPHOR BEAM     READY");
    type(frame, 170, 4.2f, "STANDBY DISPLAY   ONLINE");
    if (time_ > 5.5f) {
      frame.text(10, 212, "SYSTEM READY", 240);
      if (std::fmod(time_, 1.0f) < 0.6f) frame.fillRect(118, 212, 7, 8, 240);
    }
  }

 private:
  void type(CrtBuffer& frame, int y, float start, const char* line) const {
    if (time_ < start) return;
    char visible[31];
    snprintf(visible, sizeof(visible), "%.*s", static_cast<int>((time_ - start) * 90) + 1, line);
    frame.text(10, y, visible, 207);
  }

  float time_ = 0;
};

}  // namespace

Mode* createBootMode() { return make_mode<BootMode>(); }

}  // namespace esphome::retro_crt
