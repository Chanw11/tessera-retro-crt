#pragma once

#include "modes.h"

namespace esphome::retro_crt {

inline void draw_sky(CrtBuffer& f, int x, int y, Sky sky, uint8_t ink, uint8_t background) {
  switch (sky) {
    case Sky::Sun:
      f.fillCircle(x, y, 3, ink);
      for (int d : {-1, 1}) {
        f.vline(x, y + d * 5, y + d * 6, ink);
        f.hline(x + d * 5, x + d * 6, y, ink);
        f.set(x + d * 4, y - 4, ink);
        f.set(x + d * 4, y + 4, ink);
      }
      break;
    case Sky::Moon:
      f.fillCircle(x, y, 5, ink);
      for (int i = -4; i <= 4; ++i) {
        const int w = static_cast<int>(std::sqrt(16 - i * i));
        f.clearRect(x + 2 - w, y - 2 + i, 2 * w + 1, 1, background);
      }
      break;
    case Sky::Rain:
    case Sky::Cloud:
      f.fillCircle(x, y - 2, 3, ink);
      f.fillCircle(x - 4, y, 2, ink);
      f.fillCircle(x + 4, y, 2, ink);
      f.fillRect(x - 4, y, 9, 3, ink);
      if (sky == Sky::Rain)
        for (int i : {-3, 0, 3}) f.line(x + i, y + 4, x + i - 1, y + 5, ink);
      break;
    default: break;
  }
}

}  // namespace esphome::retro_crt
