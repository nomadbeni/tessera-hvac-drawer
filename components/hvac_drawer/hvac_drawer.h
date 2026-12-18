#pragma once

#include "esphome/components/smart_display/plugin_api.h"
#include "esphome/core/component.h"
#include "hvac_schema.h"

namespace hvac_drawer {

class HvacDrawerPlugin : public esphome::Component, public tessera::Plugin {
 public:
  void setup() override;

  // A tile's options as JSON, by its index in the layout. Tessera gives a tile its options in create() only
  // (TileContext.options) and its card none (CardContext): the tile keeps them here, its card reads them back. One
  // entry per living tile (`owner`, removed by the tile's destructor), so there is no fixed number of tiles.
  void keep_options(const void *owner, int tile, JsonObjectConst options);
  void forget_options(const void *owner);
  // False when none is kept for `tile` or it cannot be read (then it is dropped).
  bool options_of(int tile, JsonDocument &out);

 private:
  // Tessera holds a tile's options to 1280 B (OPTIONS_BYTES); the defaults it fills in and ArduinoJson's own
  // writing add a little. Anything larger is not kept.
  static constexpr size_t MAX_OPTIONS_JSON = 2048;
  struct Kept {
    const void *owner = nullptr;
    int tile = -1;
    tessera::Text json;  // PSRAM first
  };
  tessera::List<Kept> kept_;
};

}  // namespace hvac_drawer
