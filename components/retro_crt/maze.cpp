#include "modes.h"
#include "rng.h"

namespace esphome::retro_crt {
namespace {

// An open grid of junctions, with occasional closed links. Every junction retains
// at least two ways out. Walk the least recently visited branches with rounded turns.
class Maze final : public Mode {
 public:
  void begin() override {
    for (int y = 0; y < N; ++y)
      for (int x = 0; x < N; ++x)
        solid_[y][x] = x == 0 || y == 0 || x == N - 1 || y == N - 1 || (x % 3 != 1 && y % 3 != 1);
    for (int i = 0; i < 120; ++i) {
      int x = 1 + 3 * rng::range(0, 6), y = 1 + 3 * rng::range(0, 6);
      int d = rng::range(0, 3);
      const int dx = DX[d], dy = DY[d];
      if (solid_[y + dy][x + dx] || (y == 1 && !dy) || degree(x, y) < 3 ||
          degree(x + 3 * dx, y + 3 * dy) < 3) continue;
      solid_[y + dy][x + dx] = solid_[y + 2 * dy][x + 2 * dx] = true;
    }
    // 16 lighting levels per material. Preserve the warm color of distant brick.
    constexpr int swatches[][3] = {
      {252,200,150}, {249,130,77}, {225,91,55}, {211,75,47}, {193,69,48},
      {174,54,38}, {135,48,37}, {101,42,40}, {250,240,214}, {211,213,201},
      {179,185,188}, {132,141,152}, {103,175,250}, {83,148,235}, {70,128,211}, {48,97,175}
    };
    for (int m = 0; m < 16; ++m)
      for (int v = 0; v < 16; ++v)
        for (int c = 0; c < 3; ++c)
          pal_[3 * (m * 16 + v) + c] = (swatches[m][c] * (35 + v) + 25) / 50;
    for (int y = 0; y < 128; ++y) {
      for (int x = 0; x < 128; ++x) {
        const int row = y / 16;
        const int u = (x + (row & 1) * 16) % 128;
        const int grain = rng::range(0, 15);
        int brick = 2 + (row * 7 + u / 32 * 11 + row * (u / 32)) % 3;
        if (!grain) ++brick;
        if (grain > 12) --brick;
        if (y % 16 == 0 || u % 32 == 0) brick = 8;
        else if (y % 16 == 1 || u % 32 == 1) brick = grain > 6 ? 1 : 0;
        else if (y % 16 == 15 || u % 32 == 31) brick = grain > 6 ? 7 : 6;
        else if (y % 16 == 14) brick = 5;
        if (y >= 121) brick = y == 121 ? 1 : (y > 125 ? 7 : 6);
        bricks_[y][x] = brick * 16;
        const bool seam = (x % 64 == 0 || y % 64 == 0);
        const int tile = ((x / 64 + y / 64) & 1);
        const int stone = seam ? 11 : (x % 64 == 1 || y % 64 == 1 ? 8 :
                          9 + tile + (grain < 2 ? 1 : grain >= 14 ? -1 : 0));
        floor_[y][x] = stone * 16;
        ceiling_[y][x] = (seam ? 15 : (grain > 13 ? 12 : grain < 3 ? 14 : 13)) * 16;
      }
    }
    // Begin looking down a long corridor.
    visits_[1][1] = 1;
    plan();
  }

  const uint8_t* palette() const override { return pal_; }
  void update(float dt) override {
    progress_ += dt * 1.14f;
    if (progress_ >= 3) {
      progress_ -= 3;
      x_ += 3 * DX[heading_];
      y_ += 3 * DY[heading_];
      heading_ = next_;
      visits_[y_][x_] = ++stamp_;
      plan();
    }
  }

  void render(CrtBuffer& frame) override {
    constexpr float radius = 0.44f;
    const int turn = (next_ - heading_ + 4) % 4;
    float px = x_ + 0.5f, py = y_ + 0.5f, angle = heading_ * PI / 2;
    if (turn && progress_ > 3 - 2 * radius) {
      const float t = (progress_ - (3 - 2 * radius)) / (2 * radius);
      const float a = t * PI * 0.5f;
      const float forward = 3 - radius + radius * std::sin(a);
      const float across = radius * (1 - std::cos(a));
      px += DX[heading_] * forward + DX[next_] * across;
      py += DY[heading_] * forward + DY[next_] * across;
      angle += (turn == 1 ? 1 : -1) * (t * t * (3 - 2 * t)) * PI / 2;
    } else {
      px += DX[heading_] * (progress_ + radius);
      py += DY[heading_] * (progress_ + radius);
    }
    const float dx = std::cos(angle), dy = std::sin(angle);
    constexpr int mid = 120;
    constexpr float focal = 141, wall_height = 115;
    // Texture the horizontal surfaces in world coordinates. Fixed-point stepping
    // across each scanline avoids a division for every pixel on the ESP32.
    for (int r = 0; r < mid; ++r) {
      const float d = wall_height * 0.5f / (r + 0.5f);
      const float step = d * (1.0f / focal);
      const int du = static_cast<int>(-dy * step * 65536), dv = static_cast<int>(dx * step * 65536);
      int u = static_cast<int>((px + dx * d) * 65536 - 119.5f * du);
      int v = static_cast<int>((py + dy * d) * 65536 - 119.5f * dv);
      uint8_t* top = frame.data + (mid - 1 - r) * 240;
      uint8_t* bottom = frame.data + (mid + r) * 240;
      const int shade = std::max(1, 15 - static_cast<int>(d * 2));
      for (int col = 0; col < 240; ++col, u += du, v += dv) {
        int tx = (u >> 9) & 127, ty = (v >> 9) & 127;
        bottom[col] = floor_[ty][tx] + shade;
        top[col] = ceiling_[ty][tx] + shade;
      }
    }
    for (int col = 0; col < 240; ++col) {
      const float a = (col - 119.5f) / focal;
      const float rx = dx - dy * a, ry = dy + dx * a;
      int mx = static_cast<int>(px), my = static_cast<int>(py);
      const float ix = 1 / std::max(0.00001f, std::abs(rx));
      const float iy = 1 / std::max(0.00001f, std::abs(ry));
      float tx = (rx < 0 ? px - mx : mx + 1 - px) * ix;
      float ty = (ry < 0 ? py - my : my + 1 - py) * iy;
      float depth;
      bool side;
      do {
        side = ty < tx;
        if (side) { my += ry < 0 ? -1 : 1; depth = ty; ty += iy; }
        else { mx += rx < 0 ? -1 : 1; depth = tx; tx += ix; }
      } while (!solid_[my][mx]);
      const float hit = side ? px + depth * rx : py + depth * ry;
      const int u = static_cast<int>(hit * 128) & 127;
      const int shade = std::max(0, 15 - (side ? 3 : 0) - static_cast<int>(depth * 1.7f));
      const int half = std::min(mid, static_cast<int>(0.5f + wall_height * 0.5f / depth));
      const int step = static_cast<int>(depth * (65536 / wall_height));
      int v = 32768 - half * step + step / 2;
      for (int y = mid - half; y < mid + half; ++y, v += step) {
        frame.data[y * 240 + col] = bricks_[std::clamp(v >> 9, 0, 127)][u] + shade;
      }
    }
  }

 private:
  static constexpr int N = 21;
  static constexpr int DX[] = {1, 0, -1, 0};
  static constexpr int DY[] = {0, 1, 0, -1};
  int degree(int x, int y) const {
    int n = 0;
    for (int d = 0; d < 4; ++d) n += !solid_[y + DY[d]][x + DX[d]];
    return n;
  }

  void plan() {
    const int x = x_ + DX[heading_] * 3, y = y_ + DY[heading_] * 3;
    uint32_t best = UINT32_MAX;
    for (int d = 0; d < 4; ++d) {
      if (d == (heading_ + 2) % 4 || solid_[y + DY[d]][x + DX[d]]) continue;
      const uint32_t score = visits_[y + 3 * DY[d]][x + 3 * DX[d]] * 16 + rng::range(0, 9);
      if (score < best) { next_ = d; best = score; }
    }
  }

  bool solid_[N][N]{};
  uint32_t visits_[N][N]{};
  uint32_t stamp_ = 1;
  int x_ = 1, y_ = 1, heading_ = 0, next_ = 0;
  float progress_ = 0;
  uint8_t bricks_[128][128], floor_[128][128], ceiling_[128][128];
  uint8_t pal_[768];
};
}  // namespace

Mode* createMazeMode() { return make_mode<Maze>(); }
}  // namespace esphome::retro_crt
