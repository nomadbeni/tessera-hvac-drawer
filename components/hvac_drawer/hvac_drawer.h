#pragma once

#include "esphome/components/smart_display/plugin_api.h"
#include "esphome/core/component.h"
#include "hvac_schema.h"

namespace hvac_drawer {

class HvacDrawerPlugin : public esphome::Component, public tessera::Plugin {
 public:
  void setup() override;
};

}  // namespace hvac_drawer
