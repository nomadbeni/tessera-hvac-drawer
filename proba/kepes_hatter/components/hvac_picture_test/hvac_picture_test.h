#pragma once

#include "esphome/components/smart_display/plugin_api.h"
#include "esphome/core/component.h"
#include "test_math.h"

namespace hvac_picture_test {

class PictureTestPlugin : public esphome::Component, public tessera::Plugin {
 public:
  void setup() override;
  // Runs once in every pass of the screen's loop; here only to see how far apart the passes are.
  void loop() override;

  Meter loop_gap;

 private:
  uint32_t last_loop_us_ = 0;
};

}  // namespace hvac_picture_test
