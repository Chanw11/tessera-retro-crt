#include "modes.h"
#include "rng.h"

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
    elapsed_ = 0;
    color(colors_, 1, 26, 28, 54);    // wallpaper
    color(colors_, 2, 49, 47, 80);    // wallpaper pattern
    color(colors_, 3, 229, 211, 173); // window frame
    color(colors_, 4, 106, 67, 127);  // title bars
    color(colors_, 5, 38, 30, 46);    // window ink
    color(colors_, 6, 162, 121, 75);  // window shadow
    color(colors_, 7, 252, 217, 137); // highlight
    color(colors_, 8, 24, 53, 59);    // scope background
    color(colors_, 9, 106, 217, 178); // phosphor
    color(colors_, 10, 43, 86, 85);   // scope grid
    color(colors_, 11, 245, 236, 214);
  }

  void update(float dt) override { elapsed_ = std::fmod(elapsed_ + dt, 36.0f); }

  void render(CrtBuffer& frame) override {
    frame.overwrite = true;
    frame.clear(1);
    for (int y = 0; y < 240; y += 6) {
      for (int x = (y / 6 & 1) * 3; x < 240; x += 6) frame.plot(x, y, 2);
    }
    frame.clearRect(0, 0, 240, 17, 4);
    frame.text(7, 5, "RELAY DESK", 11);
    frame.text(166, 5, "REEL / 01", 7);
    const int drift = static_cast<int>(4 * std::sin(elapsed_ * PI / 18));
    panel(frame, 14, 33 + drift, 166, 99, " FILE CATALOG");
    const char* names[] = {"PULSE.DAT", "MAZE.MAP", "LUMA.REC"};
    const int selected = static_cast<int>(elapsed_ / 4) % 3;
    for (int i = 0; i < 3; ++i) {
      const int y = 56 + drift + i * 20;
      if (i == selected) frame.clearRect(21, y - 3, 80, 14, 7);
      frame.text(24, y, names[i], 5);
    }
    const int left = 79 + drift;
    const int top = 108 - drift;
    panel(frame, left, top, 146, 94, " SIGNAL VIEWER");
    frame.clearRect(left + 7, top + 23, 132, 63, 8);
    for (int x = left + 12; x < left + 139; x += 12) frame.vline(x, top + 24, top + 84, 10);
    for (int y = top + 28; y < top + 85; y += 11) frame.hline(left + 8, left + 138, y, 10);
    int last_y = top + 55;
    for (int x = 0; x < 128; ++x) {
      const float wave = std::sin(x * 0.13f - elapsed_ * 3.0f);
      const int y = top + 55 - static_cast<int>(wave * (7 + 13 * std::sin(x * 0.025f)));
      if (x) frame.line(left + 8 + x, last_y, left + 9 + x, y, 9);
      last_y = y;
    }
    frame.clearRect(12, 207, 69, 17, 4);
    frame.text(17, 212, "DEMO RUN", 11);

    const int px = 55 + static_cast<int>(19 * std::sin(elapsed_ * PI / 6));
    const int py = 55 + drift + selected * 20 - static_cast<int>(6 * std::sin(elapsed_ * PI / 2));
    frame.line(px, py, px, py + 12, 5);
    frame.line(px, py, px + 8, py + 8, 5);
    frame.line(px + 1, py + 3, px + 1, py + 10, 11);
    frame.line(px + 1, py + 3, px + 6, py + 8, 11);
    frame.overwrite = false;
  }

 private:
  static void panel(CrtBuffer& frame, int x, int y, int w, int h, const char* title) {
    frame.clearRect(x + 4, y + 5, w, h, 5);
    frame.clearRect(x, y, w, h, 3);
    frame.rect(x, y, w, h, 6);
    frame.clearRect(x + 3, y + 3, w - 6, 14, 4);
    frame.text(x + 4, y + 6, title, 11);
    frame.rect(x + w - 17, y + 5, 10, 10, 11);
    frame.hline(x + w - 15, x + w - 10, y + 11, 11);
  }

  float elapsed_ = 0;
};

class MazeMode final : public ColorMode {
 public:
  void begin() override {
    elapsed_ = 0;
    for (int i = 0; i < 32; ++i) {
      // Dark teal floor, violet ceiling, two shades of ochre wall, and mortar.
      color(colors_, i + 1, 8 + i, 13 + 2 * i, 18 + 2 * i);
      color(colors_, i + 33, 12 + i, 10 + i, 20 + 2 * i);
      color(colors_, i + 65, 42 + 5 * i, 23 + 3 * i, 18 + 2 * i);
      color(colors_, i + 97, 31 + 4 * i, 11 + 2 * i, 18 + 2 * i);
      color(colors_, i + 129, 13 + 2 * i, 14 + i, 18 + i);
    }
  }

  void update(float dt) override { elapsed_ = std::fmod(elapsed_ + dt, 28.0f); }

  void render(CrtBuffer& frame) override {
    constexpr float path[5][2] = {{2.5f, 2.5f}, {9.5f, 2.5f}, {9.5f, 9.5f}, {2.5f, 9.5f}, {2.5f, 2.5f}};
    const int leg = static_cast<int>(elapsed_ / 7);
    const float t = elapsed_ - leg * 7;
    const float walk = std::min(t / 5.8f, 1.0f);
    const float x = path[leg][0] + (path[leg + 1][0] - path[leg][0]) * walk;
    const float y = path[leg][1] + (path[leg + 1][1] - path[leg][1]) * walk;
    const float turn = std::max(0.0f, (t - 5.8f) / 1.2f);
    const float angle = PI * 0.5f * (leg + turn * turn * (3 - 2 * turn));
    const float dx = std::cos(angle);
    const float dy = std::sin(angle);
    const int horizon = 113 + static_cast<int>(std::sin(walk * 32) * (1 - turn) * 3);

    for (int row = 0; row < 240; ++row) {
      const int distance_from_horizon = std::abs(row - horizon);
      uint8_t shade = static_cast<uint8_t>(std::min(31, distance_from_horizon / 4));
      if (row > horizon && (row % 8 == 0)) shade = shade > 3 ? shade - 3 : 0;
      std::memset(frame.data + row * 240, (row < horizon ? 33 : 1) + shade, 240);
    }

    for (int column = 0; column < 240; column += 2) {
      const float spread = (column + 1 - 120) * (0.72f / 120);
      const float rx = dx - dy * spread;
      const float ry = dy + dx * spread;
      const float ix = std::abs(rx) < 0.00001f ? 100000.f : 1 / std::abs(rx);
      const float iy = std::abs(ry) < 0.00001f ? 100000.f : 1 / std::abs(ry);
      int map_x = static_cast<int>(x);
      int map_y = static_cast<int>(y);
      float tx = (rx < 0 ? x - map_x : map_x + 1 - x) * ix;
      float ty = (ry < 0 ? y - map_y : map_y + 1 - y) * iy;
      float depth = 0;
      bool side = false;
      do {
        side = ty < tx;
        if (side) {
          map_y += ry < 0 ? -1 : 1;
          depth = ty;
          ty += iy;
        } else {
          map_x += rx < 0 ? -1 : 1;
          depth = tx;
          tx += ix;
        }
      } while (!wall(map_x, map_y));

      const int height = static_cast<int>(177 / std::max(0.08f, depth));
      const int top = horizon - height / 2;
      const float hit = side ? x + depth * rx : y + depth * ry;
      const int u = static_cast<int>((hit - std::floor(hit)) * 32);
      const int light = std::clamp(static_cast<int>(32 - depth * 4) - (side ? 5 : 0), 3, 31);
      for (int row = std::max(0, top); row < std::min(240, top + height); ++row) {
        const int v = (row - top) * 40 / height;
        const bool seam = v % 8 == 0 || ((u + (v / 8 % 2) * 8) % 16 == 0);
        const int base = seam ? 129 : ((u / 8 + v / 8) % 3 == 0 ? 97 : 65);
        frame.set(column, row, static_cast<uint8_t>(base + light));
        frame.set(column + 1, row, static_cast<uint8_t>(base + light));
      }
    }
  }

 private:
  static bool wall(int x, int y) {
    if (x <= 0 || y <= 0 || x >= 12 || y >= 12) return true;
    if (y == 1 || y == 10) return x != 6;
    if (x == 1 || x == 10) return y != 6;
    return (x >= 4 && x <= 7 && y >= 4 && y <= 7) || (x == 5 && (y == 3 || y == 8));
  }

  float elapsed_ = 0;
};

class FlyingMode final : public ColorMode {
 public:
  void begin() override {
    color(colors_, 1, 23, 25, 57);
    color(colors_, 2, 61, 78, 121);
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
  Star stars_[42]{};
  Flight flights_[6]{};
  float time_ = 0;
};

}  // namespace

Mode* createDesktopMode() { return make_mode<DesktopMode>(); }
Mode* createMazeMode() { return make_mode<MazeMode>(); }
Mode* createFlyingMode() { return make_mode<FlyingMode>(); }

}  // namespace esphome::retro_crt
