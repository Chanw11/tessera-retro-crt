#pragma once

#include "modes.h"

#include <array>
#include <string_view>

namespace esphome::retro_crt {

constexpr int FRAME_WIDTH = CrtBuffer::W * 2;
constexpr int FRAME_HEIGHT = CrtBuffer::H * 2;

enum class Scene : uint8_t {
  Matrix, Clock, Terminal, Starfield, Life, Scope, Pong, Snake, Boot,
  Desktop, Fire, Plasma, Trails, Pipes, Tunnel, Lava, Maze, Flying, None
};
constexpr size_t SCENE_COUNT = static_cast<size_t>(Scene::None);

enum class Playback : uint8_t { Single, Sequential, Shuffle };
enum class Phosphor : uint8_t { Green, Amber, White };

struct Playlist {
  std::array<Scene, SCENE_COUNT> scenes{};
  size_t count = 0;

  void add(Scene scene);
  void add_all_if_empty();
  size_t index_of(Scene scene) const;
};

Scene scene_from_id(std::string_view id);

struct Settings {
  Playback playback = Playback::Sequential;
  Phosphor phosphor = Phosphor::Green;
  int interval_seconds = 180;
  int scanlines = 35;
  int fps = 20;
  bool afterglow = true;
  bool flicker = false;
  bool transition = true;
  bool resume = true;
};

class Player {
 public:
  bool start(const Settings& settings, const Playlist& playlist, Scene previous, uint32_t now);
  void render(uint32_t* output, uint32_t now);
  void set_clock(const ClockTime& value);
  Scene scene() const { return active_ ? playlist_.scenes[index_] : Scene::None; }

 private:
  bool switch_scene(size_t index);
  size_t next_scene();
  void render_mode(float dt);
  void compose(uint32_t* output, float aperture);
  void prepare_luts(const uint8_t* palette, unsigned exposure);

  Settings settings_{};
  Playlist playlist_{};
  std::array<size_t, SCENE_COUNT> shuffle_{};
  size_t shuffle_next_ = 0;
  size_t index_ = 0;
  size_t pending_index_ = 0;
  CrtBuffer work_{};
  PixelBuffer<uint8_t> phosphor_buffer_;
  std::unique_ptr<Mode> active_;
  ClockTime clock_{};
  uint32_t frame_at_ = 0;
  uint32_t show_until_ = 0;
  uint32_t transition_at_ = 0;
  bool transitioning_ = false;
  bool switched_ = false;
  std::array<uint32_t, 256> lit_{};
  std::array<uint32_t, 256> shaded_{};
};

}  // namespace esphome::retro_crt
