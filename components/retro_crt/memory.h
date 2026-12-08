#pragma once

#include <cstddef>
#include <cstdlib>
#include <memory>

#ifdef ESP_PLATFORM
#include <esp_heap_caps.h>
#endif

namespace esphome::retro_crt {

inline void* allocate_pixels(std::size_t bytes) {
#ifdef ESP_PLATFORM
  return heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
  return std::malloc(bytes);
#endif
}

struct ReleasePixels {
  void operator()(void* ptr) const { std::free(ptr); }
};

template<typename T>
using PixelBuffer = std::unique_ptr<T[], ReleasePixels>;

}  // namespace esphome::retro_crt
