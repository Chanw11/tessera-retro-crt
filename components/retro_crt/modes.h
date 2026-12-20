#pragma once

#include "gfx.h"
#include "memory.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>
#include <utility>

namespace esphome::retro_crt {

constexpr float PI = 3.14159265358979323846f;

enum class Sky : uint8_t { Unknown, Sun, Moon, Cloud, Rain };

struct ClockTime {
  int year = 0;
  int month = 0;
  int day = 0;
  int hour = 0;
  int minute = 0;
  int second = 0;
  bool hour24 = true;
  Sky sky = Sky::Unknown;
};

class Mode {
 public:
  static void* operator new(std::size_t bytes, const std::nothrow_t&) noexcept {
    return allocate_pixels(bytes);
  }
  static void operator delete(void* ptr) noexcept { std::free(ptr); }
  static void operator delete(void* ptr, const std::nothrow_t&) noexcept { std::free(ptr); }

  virtual ~Mode() = default;
  virtual const char* id() const { return ""; }
  virtual const char* name() const { return ""; }
  virtual void begin() = 0;
  virtual void update(float dt) = 0;
  virtual void render(CrtBuffer& frame) = 0;
  virtual uint8_t decay() const { return 200; }
  virtual const uint8_t* palette() const { return nullptr; }
  virtual void set_clock(const ClockTime&) {}
};

template<typename T, typename... Args>
Mode* make_mode(Args&&... args) {
  return new (std::nothrow) T(std::forward<Args>(args)...);
}

Mode* createBootMode();
Mode* createClockMode();
Mode* createTerminalMode();
Mode* createPongMode();
Mode* createSnakeMode();
Mode* createMatrixMode();
Mode* createStarfieldMode();
Mode* createLifeMode();
Mode* createScopeMode();
Mode* createDesktopMode();
Mode* createFireMode();
Mode* createPlasmaMode();
Mode* createTrailsMode();
Mode* createPipesMode();
Mode* createTunnelMode();
Mode* createLavaMode();
Mode* createMazeMode();
Mode* createSpiroMode();
Mode* createPrismMode();
Mode* createKaleidoMode();
Mode* createVortexMode();
Mode* createFlyingMode();

}  // namespace esphome::retro_crt
