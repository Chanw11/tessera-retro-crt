#include "retro_crt.h"

#include "esphome/core/log.h"

namespace esphome::retro_crt {
namespace {

constexpr const char* TAG = "retro_crt";
constexpr size_t FRAME_BYTES = FRAME_WIDTH * FRAME_HEIGHT * sizeof(uint16_t);

Settings read_settings(JsonObjectConst options) {
  Settings settings;
  const std::string_view playback = options["playback"] | "sequential";
  if (playback == "single") settings.playback = Playback::Single;
  if (playback == "shuffle") settings.playback = Playback::Shuffle;
  const std::string_view color = options["phosphor"] | "green";
  if (color == "amber") settings.phosphor = Phosphor::Amber;
  if (color == "white") settings.phosphor = Phosphor::White;
  settings.interval_seconds = std::clamp(options["seconds"] | settings.interval_seconds, 10, 600);
  settings.scanlines = std::clamp(options["scanlines"] | settings.scanlines, 0, 65);
  settings.fps = std::clamp(options["fps"] | settings.fps, 10, 30);
  settings.afterglow = options["afterglow"] | settings.afterglow;
  settings.flicker = options["flicker"] | settings.flicker;
  settings.transition = options["transition"] | settings.transition;
  settings.resume = options["resume"] | settings.resume;
  return settings;
}

Playlist read_playlist(JsonObjectConst options) {
  Playlist list;
  for (JsonVariantConst item : options["scenes"].as<JsonArrayConst>()) {
    list.add(scene_from_id(item["value"] | ""));
  }
  return list;
}

}  // namespace

class RetroSaver final : public tessera::Saver {
 public:
  explicit RetroSaver(RetroCrt& owner) : owner_(owner) {}
  ~RetroSaver() override {
    if (owner_.saver_ == this) owner_.set_saver(nullptr);
    if (image_) lv_obj_delete(image_);
  }

  void show(const tessera::SaverContext& context) override {
    if (context.width < FRAME_WIDTH || context.height < FRAME_HEIGHT) {
      message(context.parent, "Retro CRT needs a 480 x 480 screen.");
      return;
    }

    const auto settings = read_settings(context.options);
    pixels_.reset(static_cast<uint32_t*>(allocate_pixels(FRAME_BYTES)));
    const uint32_t now = lv_tick_get();
    if (!pixels_ || !player_.start(settings, read_playlist(context.options), owner_.playback_, now)) {
      pixels_.reset();
      ESP_LOGW(TAG, "Insufficient PSRAM to start the screensaver");
      message(context.parent, "Retro CRT needs more free memory.");
      return;
    }

    on_tick(tessera::epoch());
    draw(now);
    descriptor_.header.magic = LV_IMAGE_HEADER_MAGIC;
    descriptor_.header.cf = LV_COLOR_FORMAT_RGB565;
    descriptor_.header.w = FRAME_WIDTH;
    descriptor_.header.h = FRAME_HEIGHT;
    descriptor_.header.stride = FRAME_WIDTH * sizeof(uint16_t);
    descriptor_.data_size = FRAME_BYTES;
    descriptor_.data = reinterpret_cast<const uint8_t*>(pixels_.get());
    image_ = lv_image_create(context.parent);
    lv_obj_set_clickable(image_, false);
    lv_obj_set_scrollable(image_, false);
    lv_obj_add_event_cb(image_, [](lv_event_t* event) {
      static_cast<RetroSaver*>(lv_event_get_user_data(event))->image_ = nullptr;
    }, LV_EVENT_DELETE, this);
    lv_image_set_src(image_, &descriptor_);
    lv_obj_center(image_);

    interval_ms_ = (1000 + settings.fps - 1) / settings.fps;
    next_frame_ = now + interval_ms_;
    owner_.set_saver(this);
  }

  void animate(uint32_t now) {
    if (!image_ || static_cast<int32_t>(now - next_frame_) < 0) return;
    next_frame_ += interval_ms_;
    if (static_cast<int32_t>(now - next_frame_) >= 0) next_frame_ = now + interval_ms_;
    draw(now);
  }

  void on_state(JsonObjectConst data) override {
    const std::string_view state = data["state"] | "";
    if (state == "below_horizon" || state == "clear-night") sky_ = Sky::Moon;
    else if (state == "above_horizon" || state == "sunny") sky_ = Sky::Sun;
    else if (state == "rainy" || state == "pouring" || state == "lightning-rainy") sky_ = Sky::Rain;
    else if (state.empty() || state == "unknown" || state == "unavailable") sky_ = Sky::Unknown;
    else sky_ = Sky::Cloud;
    on_tick(tessera::epoch());
  }

  void on_tick(uint32_t epoch) override {
    if (!epoch) {
      ClockTime time;
      time.sky = sky_;
      player_.set_clock(time);
      return;
    }
    const auto t = tessera::local_time(epoch);
    const auto text = tessera::clock_text(epoch);
    const bool hour24 = text.find(' ') == std::string::npos;
    player_.set_clock({t.year, t.month, t.day, t.hour, t.minute, t.second, hour24, sky_});
  }

 private:
  static void message(lv_obj_t* parent, const char* text) {
    auto* label = tessera::ui::label(parent, tessera::Font::BODY, theme::INK);
    tessera::ui::set_text(label, text);
    lv_obj_center(label);
  }

  void draw(uint32_t now) {
    player_.render(pixels_.get(), now);
    if (image_ && player_.scene() == Scene::None) {
      message(lv_obj_get_parent(image_), "Retro CRT needs more free memory.");
      lv_obj_delete(image_);
      owner_.set_saver(nullptr);
    }
    if (image_) lv_obj_invalidate(image_);
  }

  RetroCrt& owner_;
  Player player_;
  Sky sky_ = Sky::Unknown;
  PixelBuffer<uint32_t> pixels_;
  lv_image_dsc_t descriptor_{};
  lv_obj_t* image_ = nullptr;
  uint32_t interval_ms_ = 50;
  uint32_t next_frame_ = 0;
};

void RetroCrt::setup() {
  add_saver("gallery", tessera::SaverStep::OWN, [this] { return new RetroSaver(*this); });
  disable_loop();
}

void RetroCrt::set_saver(RetroSaver* saver) {
  saver_ = saver;
  if (saver_) enable_loop();
  else disable_loop();
}

void RetroCrt::loop() {
  if (saver_) saver_->animate(lv_tick_get());
}

}  // namespace esphome::retro_crt
