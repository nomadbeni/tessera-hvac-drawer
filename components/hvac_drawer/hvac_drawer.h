#pragma once

#include "esphome/components/smart_display/plugin_api.h"
#include "esphome/core/component.h"
#include "hvac_schema.h"

namespace hvac_drawer {

class HvacDrawerPlugin : public esphome::Component, public tessera::Plugin {
 public:
  void setup() override;

  // A tile's options as JSON, by its index in the layout. Tessera gives a tile its options in create() only
  // (TileContext.options) and its card none (CardContext): the tile keeps them here, its card reads them back.
  void keep_options(int tile, JsonObjectConst options);
  bool options_of(int tile, JsonDocument &out) const;

 private:
  static constexpr int MAX_KEPT = 8;  // HVAC tiles on the screen's pages; past that the oldest is forgotten
  struct Kept {
    int tile = -1;
    tessera::Text json;  // PSRAM first; at most the 1280 B of a tile's options
  };
  Kept kept_[MAX_KEPT];
  int next_kept_ = 0;
};

}  // namespace hvac_drawer
