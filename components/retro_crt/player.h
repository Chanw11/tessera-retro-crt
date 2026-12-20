#pragma once

#include "modes.h"

#include <array>
#include <string_view>

namespace esphome::retro_crt {

constexpr int FRAME_WIDTH = CrtBuffer::W * 2;
constexpr int FRAME_HEIGHT = CrtBuffer::H * 2;

enum class Scene : uint8_t {
  Maze, Pipes, Trails, Spiro, Prism, Kaleido, Vortex, Desktop, Flying, Fire, Plasma, Tunnel, Lava,
  Matrix, Clock, Terminal, Starfield, Life, Scope, Pong, Snake, Boot, None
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
  int interval_seconds = 60;
  int scanlines = 15;
  int fps = 20;
  bool afterglow = true;
  bool flicker = false;
  bool transition = true;
  bool resume = true;
};

// Owned by the plugin across standby sessions. Only the active animation uses pixel memory.
struct PlaybackState {
  Playlist playlist{};
  Playback playback = Playback::Sequential;
  uint32_t duration = 0;
  uint32_t remaining = 0;
  std::array<size_t, SCENE_COUNT> order{};
  size_t position = 0;
};

class Player {
 public:
  bool start(const Settings& settings, const Playlist& playlist, PlaybackState& state, uint32_t now);
  void render(uint32_t* output, uint32_t now);
  void set_clock(const ClockTime& value);
  Scene scene() const { return active_ ? current() : Scene::None; }

 private:
  Scene current() const { return state_->playlist.scenes[state_->order[state_->position]]; }
  void new_round();
  void advance();
  bool load_scene();
  void render_mode(float dt);
  void compose(uint32_t* output, float aperture);
  void prepare_luts(const uint8_t* palette, unsigned exposure);

  Settings settings_{};
  PlaybackState* state_ = nullptr;
  CrtBuffer work_{};
  PixelBuffer<uint8_t> phosphor_buffer_;
  std::unique_ptr<Mode> active_;
  ClockTime clock_{};
  uint32_t frame_at_ = 0;
  bool opening_ = false;
  std::array<uint32_t, 256> lit_{};
  std::array<uint32_t, 256> shaded_{};
};

}  // namespace esphome::retro_crt
