#include "player.h"
#include "rng.h"

namespace esphome::retro_crt {
namespace {

constexpr size_t LOGICAL_PIXELS = CrtBuffer::W * CrtBuffer::H;
constexpr uint32_t HALF_TRANSITION_MS = 260;
constexpr const char* SCENE_IDS[] = {
    "maze", "pipes", "trails", "spiro", "prism", "kaleido", "vortex", "desktop", "flying",
    "fire", "plasma", "tunnel", "lava",
    "matrix", "clock", "terminal", "starfield", "life", "scope", "pong", "snake", "boot",
};
static_assert(std::size(SCENE_IDS) == SCENE_COUNT);

using Factory = Mode* (*)();
constexpr Factory FACTORIES[] = {
    createMazeMode, createPipesMode, createTrailsMode,
    createSpiroMode, createPrismMode, createKaleidoMode, createVortexMode, createDesktopMode,
    createFlyingMode, createFireMode, createPlasmaMode,
    createTunnelMode, createLavaMode,
    createMatrixMode, createClockMode, createTerminalMode, createStarfieldMode, createLifeMode,
    createScopeMode, createPongMode, createSnakeMode, createBootMode,
};
static_assert(std::size(FACTORIES) == SCENE_COUNT);

uint16_t rgb565(unsigned r, unsigned g, unsigned b) {
  return static_cast<uint16_t>(((r & 248) << 8) | ((g & 252) << 3) | (b >> 3));
}

uint32_t doubled(uint16_t rgb) { return rgb * 0x10001u; }

}  // namespace

Scene scene_from_id(std::string_view id) {
  for (size_t i = 0; i < SCENE_COUNT; ++i) {
    if (id == SCENE_IDS[i]) return static_cast<Scene>(i);
  }
  return Scene::None;
}

size_t Playlist::index_of(Scene scene) const {
  return static_cast<size_t>(std::find(scenes.begin(), scenes.begin() + count, scene) - scenes.begin());
}

void Playlist::add(Scene scene) {
  if (scene != Scene::None && count < scenes.size() && index_of(scene) == count) {
    scenes[count++] = scene;
  }
}

void Playlist::add_all_if_empty() {
  if (count) return;
  for (size_t i = 0; i < SCENE_COUNT; ++i) add(static_cast<Scene>(i));
}

bool Player::start(const Settings& settings, const Playlist& playlist, PlaybackState& state, uint32_t now) {
  settings_ = settings;
  state_ = &state;
  Playlist chosen = playlist;
  chosen.add_all_if_empty();
  const uint32_t duration = std::clamp(settings.interval_seconds, 10, 600) * 1000U;
  if (!settings.resume || state.playback != settings.playback || state.duration != duration ||
      state.playlist.count != chosen.count || state.playlist.scenes != chosen.scenes) {
    state.playlist = chosen;
    state.playback = settings.playback;
    state.duration = state.remaining = duration;
    new_round();
  }
  active_.reset();
  phosphor_buffer_.reset(static_cast<uint8_t*>(allocate_pixels(LOGICAL_PIXELS)));
  work_.data = phosphor_buffer_.get();
  frame_at_ = now;
  opening_ = false;
  return work_.data && load_scene();
}

void Player::new_round() {
  auto& s = *state_;
  s.position = 0;
  for (size_t i = 0; i < s.playlist.count; ++i) s.order[i] = i;
  if (s.playback != Playback::Shuffle) return;
  for (size_t i = s.playlist.count - 1; i > 0; --i)
    std::swap(s.order[i], s.order[rng::range(0, static_cast<int>(i))]);
}

void Player::advance() {
  auto& s = *state_;
  const size_t previous = s.order[s.position];
  if (++s.position < s.playlist.count) return;
  new_round();
  if (s.playlist.count > 1 && s.order[0] == previous) std::swap(s.order[0], s.order[1]);
}

bool Player::load_scene() {
  active_.reset();
  // If a large demo cannot fit, try the other choices once instead of showing a black frame.
  for (size_t i = 0; i < state_->playlist.count; ++i) {
    active_.reset(FACTORIES[static_cast<size_t>(current())]());
    if (active_) {
      work_.overwrite = false;
      work_.clear();
      active_->set_clock(clock_);
      active_->begin();
      return true;
    }
    if (settings_.playback == Playback::Single) break;
    advance();
  }
  return false;
}

void Player::set_clock(const ClockTime& value) {
  clock_ = value;
  if (active_) active_->set_clock(value);
}

void Player::render(uint32_t* output, uint32_t now) {
  if (!work_.data) return;
  const uint32_t elapsed = now - frame_at_;  // unsigned subtraction survives tick wrap
  frame_at_ = now;
  auto& s = *state_;
  float aperture = 1.0f;
  if (s.playlist.count > 1 && s.playback != Playback::Single) {
    // Real elapsed time drives rotation, independent of frame rate and the animation time cap.
    // Center the collapse on the deadline, so it never adds time to the playlist.
    if (elapsed >= s.remaining) {
      const uint32_t late = elapsed - s.remaining;
      s.remaining = s.duration - (late < s.duration ? late : 0);
      advance();
      load_scene();
      opening_ = settings_.transition;
    } else {
      s.remaining -= elapsed;
    }
    if (opening_) {
      const uint32_t age = s.duration - s.remaining;
      opening_ = age < HALF_TRANSITION_MS;
      if (opening_) aperture = age / static_cast<float>(HALF_TRANSITION_MS);
    }
    if (settings_.transition && s.remaining < HALF_TRANSITION_MS)
      aperture = s.remaining / static_cast<float>(HALF_TRANSITION_MS);
  }
  const float dt = std::min(elapsed, uint32_t{120}) * 0.001f;
  if (active_) render_mode(dt);
  compose(output, aperture);
}

void Player::render_mode(float dt) {
  const unsigned decay = settings_.afterglow && !active_->palette() ? active_->decay() : 0;
  if (decay == 0) {
    work_.clear();
  } else if (dt > 0) {
    // Upstream decay is measured per video frame. Keep its persistence across FPS settings.
    const unsigned effective = static_cast<unsigned>(256.0f * std::pow(decay / 256.0f, dt * 30));
    for (size_t i = 0; i < LOGICAL_PIXELS; ++i) {
      work_.data[i] = static_cast<uint8_t>((work_.data[i] * effective) >> 8);
    }
  }
  active_->update(dt);
  active_->render(work_);
}

void Player::prepare_luts(const uint8_t* palette, unsigned exposure) {
  constexpr uint8_t PHOSPHORS[][3] = {{100, 255, 135}, {255, 182, 65}, {224, 238, 255}};
  const auto& phosphor = PHOSPHORS[static_cast<size_t>(settings_.phosphor)];
  const unsigned scan = 100 - settings_.scanlines;
  for (unsigned i = 0; i < lit_.size(); ++i) {
    const unsigned glow = i + (i * (255 - i)) / 512;
    unsigned r = palette ? palette[i * 3] : glow * phosphor[0] / 255;
    unsigned g = palette ? palette[i * 3 + 1] : glow * phosphor[1] / 255;
    unsigned b = palette ? palette[i * 3 + 2] : glow * phosphor[2] / 255;
    r = r * exposure / 256;
    g = g * exposure / 256;
    b = b * exposure / 256;
    lit_[i] = doubled(rgb565(r, g, b));
    shaded_[i] = doubled(rgb565(r * scan / 100, g * scan / 100, b * scan / 100));
  }
}

void Player::compose(uint32_t* output, float aperture) {
  if (!active_) {
    std::fill_n(output, FRAME_WIDTH * FRAME_HEIGHT / 2, 0);
    return;
  }
  const unsigned exposure = settings_.flicker ? rng::range(242, 256) : 256;
  prepare_luts(active_->palette(), exposure);

  const int height = aperture < 0.24f ? 1 : std::max(1, static_cast<int>(CrtBuffer::H * aperture * aperture));
  const int width = aperture < 0.24f ? std::max(1, static_cast<int>(CrtBuffer::W * aperture / 0.24f)) : CrtBuffer::W;
  const int left = (CrtBuffer::W - width) / 2;
  const int top = (CrtBuffer::H - height) / 2;
  if (aperture < 1.0f) std::fill_n(output, FRAME_WIDTH * FRAME_HEIGHT / 2, 0);

  // Packed pairs keep the two physical columns of each logical pixel together.
  for (int y = 0; y < height; ++y) {
    const auto* src = work_.data + (y * CrtBuffer::H / height) * CrtBuffer::W;
    auto* bright = output + (top + y) * 2 * CrtBuffer::W + left;
    auto* dark = bright + CrtBuffer::W;
    if (width == CrtBuffer::W && height > 1) {
      for (int x = 0; x < width; ++x) {
        const auto index = src[x];
        bright[x] = lit_[index];
        dark[x] = shaded_[index];
      }
    } else {
      const uint32_t beam = doubled(rgb565(216, 242, 230));
      for (int x = 0; x < width; ++x) bright[x] = beam;
    }
  }
}

}  // namespace esphome::retro_crt
