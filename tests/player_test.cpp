// Desktop test for the same Player used by the Guition firmware.
#include "player.h"

#include <array>
#include <cassert>
#include <cstdio>

using namespace esphome::retro_crt;
namespace {
constexpr size_t N = FRAME_HEIGHT * FRAME_WIDTH / 2;
std::array<uint32_t, N> pixels, previous;
const char* const ids[] = {"maze","pipes","trails","spiro","prism","kaleido","vortex","desktop",
                           "flying","fire","plasma","tunnel","lava","matrix","clock","terminal",
                           "starfield","life","scope","pong","snake","boot"};
static_assert(std::size(ids) == SCENE_COUNT);

void frame(Player& p, uint32_t t) {
  p.render(pixels.data(), t);
  assert(p.scene() != Scene::None);
  assert(std::any_of(pixels.begin(), pixels.end(), [](uint32_t c) { return c != 0; }));
}

void test_rounds(bool transition, Playback playback) {
  Player player;
  PlaybackState state;
  Settings s;
  s.playback = playback;
  s.transition = transition;
  s.interval_seconds = 10;
  uint32_t start = UINT32_MAX - 9900;  // tick wrap inside the first transition
  assert(player.start(s, {}, state, start));
  Scene last = Scene::None;
  for (int round = 0; round < 3; ++round) {
    Playlist played;
    for (size_t i = 0; i < SCENE_COUNT; ++i) {
      frame(player, start);
      const Scene current = player.scene();
      assert(current != last);
      if (playback == Playback::Sequential) assert(current == scene_from_id(ids[i]));
      last = current;
      played.add(current);
      frame(player, start + 260);
      frame(player, start + 9999);
      assert(player.scene() == current && state.remaining == 1);
      start += 10000;
    }
    assert(played.count == SCENE_COUNT);
  }
}

void test_resume() {
  Playlist picked;
  for (const char* id : {"trails", "trails", "matrix", "bogus", "maze"}) picked.add(scene_from_id(id));
  assert(picked.count == 3);
  Settings s;
  PlaybackState state;
  for (int wake = 0; wake < 6; ++wake) {
    Player fresh;
    assert(fresh.start(s, picked, state, wake * 500000));
    assert(fresh.scene() == Scene::Trails);
    frame(fresh, wake * 500000 + 10000);
  }
  Player player;
  assert(player.start(s, picked, state, 0));
  assert(player.scene() == Scene::Matrix);
  frame(player, 60150);
  assert(player.scene() == Scene::Maze && state.remaining == 59850);
  frame(player, 120000);
  assert(player.scene() == Scene::Trails);
  s.playback = Playback::Shuffle;
  assert(player.start(s, picked, state, 0));
  const auto order = state.order;
  frame(player, 69000);
  assert(state.position == 1);
  assert(player.start(s, picked, state, 1000000));
  assert(state.position == 1 && state.order == order && state.remaining == 51000);
  s.playback = Playback::Sequential;
  assert(player.start(s, picked, state, 0));
  frame(player, 60100);
  s.resume = false;
  assert(player.start(s, picked, state, 0));
  assert(player.scene() == Scene::Trails && state.remaining == 60000);
  s.playback = Playback::Single;
  assert(player.start(s, picked, state, 0));
  frame(player, 9000000);
  assert(player.scene() == Scene::Trails);
  s.playback = Playback::Shuffle;
  Playlist one;
  one.add(Scene::Pipes);
  assert(player.start(s, one, state, 0));
  frame(player, 10000000);
  assert(player.scene() == Scene::Pipes);
}

void test_animation(int seconds, int step) {
  Player p;
  Settings s;
  PlaybackState state;
  s.interval_seconds = seconds;
  s.transition = false;
  s.afterglow = step == 50;
  assert(p.start(s, {}, state, 0));
  uint32_t now = 0;
  for (size_t i = 0; i < SCENE_COUNT; ++i) {
    assert(static_cast<size_t>(scene_from_id(ids[i])) == i);
    int still = 0, max_still = 0, changes = 0;
    for (int age = 0; age < seconds * 1000; age += step, now += step) {
      p.set_clock({2026, 12, 7, 20, (age / 60000) % 60, (age / 1000) % 60, true,
                   static_cast<Sky>((age / 2000) % 5)});
      frame(p, now);
      assert(p.scene() == scene_from_id(ids[i]));
      if (age && previous == pixels) {
        still += step;
        max_still = std::max(max_still, still);
      } else {
        ++changes;
        previous = pixels;
        still = 0;
      }
    }
    std::printf("%-10s %d s, %d changed frames, longest hold %d ms\n", ids[i],seconds,changes,max_still);
    assert(changes >= seconds / 2 && max_still < 5500);
  }
  frame(p, now);
  assert(p.scene() == Scene::Maze);
}

void test_pipes() {
  // Exercise many complete grid resets, checking all four margins every frame.
  std::unique_ptr<Mode> mode(createPipesMode());
  mode->begin();
  std::array<uint8_t, 240*240> data{}, prior{};
  CrtBuffer fb;
  fb.data = data.data();
  int still = 0, longest = 0;
  for (int n = 0; n < 24000; ++n) {
    mode->update(0.05f);
    mode->render(fb);
    assert(std::any_of(data.begin(), data.end(), [](uint8_t c) {return c != 0;}));
    if (prior == data) longest = std::max(longest, ++still);
    else { still = 0; prior = data; }
    for (int i = 0; i < 240; ++i) {
      for (int j = 0; j < 4; ++j) {
        assert(!fb.get(j,i) && !fb.get(239-j,i) && !fb.get(i,j) && !fb.get(i,239-j));
      }
    }
  }
  std::printf("Pipes, 24000 frames. Longest hold %d ms\n", longest * 50);
  assert(longest < 10);
}
}  // namespace

int main(int argc, char**) {
  std::setbuf(stdout, nullptr);
  test_resume();
  for (bool transition : {false, true}) {
    test_rounds(transition, Playback::Sequential);
    test_rounds(transition, Playback::Shuffle);
  }
  test_pipes();
  test_animation(10, 50);
  test_animation(argc > 1 ? 600 : 30, 100);
  std::puts("All tests passed.");
}
