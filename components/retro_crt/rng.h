// Xorshift generator adapted from ESP32 CRT Monitor by chrismaddahl. See LICENSE.
#pragma once

#include <cstdint>
#ifdef ESP_PLATFORM
#include <esp_random.h>
#endif

namespace esphome::retro_crt::rng {

inline uint32_t next() {
#ifdef ESP_PLATFORM
  static uint32_t state = esp_random() | 1U;
#else
  static uint32_t state = 0x6a31c027U;
#endif
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return state;
}

inline int range(int low, int high) {
  return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

inline float uniform(float low, float high) {
  return low + (high - low) * ((next() >> 8) * (1.0f / 16777216.0f));
}

inline bool chance(uint32_t percent) { return next() % 100 < percent; }

}  // namespace esphome::retro_crt::rng
