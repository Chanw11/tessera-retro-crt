#pragma once

#include "esphome/components/smart_display/plugin_api.h"
#include "esphome/core/component.h"
#include "player.h"

namespace esphome::retro_crt {

class RetroSaver;

class RetroCrt final : public Component, public tessera::Plugin {
 public:
  void setup() override;
  void loop() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

 private:
  friend class RetroSaver;
  void set_saver(RetroSaver* saver);

  RetroSaver* saver_ = nullptr;
  Scene previous_ = Scene::None;
};

}  // namespace esphome::retro_crt
