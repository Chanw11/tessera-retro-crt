// Adapted from ESP32 CRT Monitor by chrismaddahl. See LICENSE.
// 3D-Sternenflug: Perspektivprojektion von der Bildmitte, nahe Sterne heller und
// größer. Mit Nachleuchten entstehen Lichtstreifen. Gelegentlich "Warp".
#include <math.h>

#include "modes.h"
#include "rng.h"

namespace esphome::retro_crt {

namespace {

constexpr int NUM_STARS = 320;
constexpr float FOCAL = 110.0f;
constexpr float SPEED = 0.28f;      // z-Einheiten pro Sekunde
constexpr float WARP_SPEED = 2.2f;
constexpr float WARP_DURATION = 3.5f;

inline float frand(float lo, float hi) { return rng::uniform(lo, hi); }

struct Star {
  float x, y, z;
  float px, py;  // letzte Projektion
  bool visible;
};

class StarfieldMode : public Mode {
 public:
  uint8_t decay() const override { return 185; }

  void begin() override {
    for (Star& s : stars_) spawn(s, frand(0.05f, 1.0f));
    warpT_ = -1;
    nextWarp_ = frand(12, 30);
  }

  void update(float dt) override {
    // Warp-Steuerung: sanft hoch und wieder runter (Sinus-Hüllkurve)
    float speed = SPEED;
    nextWarp_ -= dt;
    if (warpT_ < 0 && nextWarp_ <= 0) warpT_ = 0;
    if (warpT_ >= 0) {
      warpT_ += dt;
      const float env = sinf(PI * std::min(1.0f, warpT_ / WARP_DURATION));
      speed += (WARP_SPEED - SPEED) * env * env;
      if (warpT_ >= WARP_DURATION) {
        warpT_ = -1;
        nextWarp_ = frand(20, 45);
      }
    }
    speed_ = speed;

    for (Star& s : stars_) {
      s.z -= speed * dt;
      if (s.z <= 0.03f) spawn(s, 1.0f);
    }
  }

  void render(CrtBuffer& fb) override {
    for (Star& s : stars_) {
      const float sx = 120 + s.x / s.z * FOCAL;
      const float sy = 120 + s.y / s.z * FOCAL;
      if (sx < -2 || sx > 242 || sy < -2 || sy > 242) {
        spawn(s, 1.0f);
        continue;
      }
      const float near = 1.0f - s.z;  // 0 fern .. 1 nah
      const uint8_t v = (uint8_t)std::min(255.0f, 30 + 225 * near * near);
      if (s.visible) {
        fb.lineSmooth(s.px, s.py, sx, sy, v);
      } else {
        fb.plot((int)sx, (int)sy, v);
      }
      if (s.z < 0.3f) fb.fillRect((int)sx, (int)sy, 2, 2, v);
      s.px = sx;
      s.py = sy;
      s.visible = true;
    }
  }

 private:
  void spawn(Star& s, float z) {
    s.x = frand(-1.1f, 1.1f);
    s.y = frand(-1.1f, 1.1f);
    // nicht genau im Zentrum, sonst bleiben sie dort stehen
    if (fabsf(s.x) < 0.04f && fabsf(s.y) < 0.04f) s.x = 0.08f;
    s.z = z;
    s.visible = false;
  }

  Star stars_[NUM_STARS];
  float warpT_ = -1;
  float nextWarp_ = 20;
  float speed_ = SPEED;
};

}  // namespace

Mode* createStarfieldMode() { return make_mode<StarfieldMode>(); }

}  // namespace esphome::retro_crt
