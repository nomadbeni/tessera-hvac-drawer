#pragma once

#include <cmath>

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

  // The last thing sent from a popup of a picture tile or card (a confirmed tap, an option, a value), for the view that
  // shows that entity: a popup outlives the tile it came from, so it never points at one.
  struct SentTap {
    uint32_t number = 0;  // counts up with each
    tessera::Text entity, rev;
    int index = -1;
    bool sent = false;
    double value = NAN;  // the number that was set
  };
  void tell_tap(const char *entity, const char *rev, int index, bool sent, double value = NAN);
  const SentTap &sent_tap() const { return sent_tap_; }

  // Who asked the question that shows, so its mark goes the moment the popup does, whatever closed it. One popup shows
  // at a time. The asker takes its question back when it goes first.
  class Asker {
   public:
    virtual void question_over() = 0;

   protected:
    ~Asker() = default;
  };
  uint32_t ask(Asker *asker);             // the number of a new question; the one before is over
  void end_question(uint32_t number);     // its popup is gone; nothing for an older question
  void forget_question(const Asker *asker);

  // The last history request, also of a popup that is closed: the integration counts it for the next one of that value.
  struct HistoryAsk {
    tessera::Text entity;
    int slot = -1;
    uint32_t ms = 0;
  };
  void tell_history(const char *entity, int slot, uint32_t ms) {
    history_ask_.entity = entity;
    history_ask_.slot = slot;
    history_ask_.ms = ms;
  }
  const HistoryAsk &history_ask() const { return history_ask_; }

  // Receives replies to tessera::send() (hvac_drawer/history) while TrendPopup is open.
  class TrendListener {
   public:
    virtual void on_history(JsonObjectConst msg) = 0;

   protected:
    ~TrendListener() = default;
  };
  void set_trend_listener(TrendListener *listener) { trend_listener_ = listener; }
  void clear_trend_listener(const TrendListener *listener) {
    if (trend_listener_ == listener) trend_listener_ = nullptr;
  }
  // Receives replies to tessera::send() (hvac_drawer/options) while SelectPopup is open.
  class SelectListener {
   public:
    virtual void on_options(JsonObjectConst msg) = 0;

   protected:
    ~SelectListener() = default;
  };
  void set_select_listener(SelectListener *listener) { select_listener_ = listener; }
  void clear_select_listener(const SelectListener *listener) {
    if (select_listener_ == listener) select_listener_ = nullptr;
  }
  // Receives replies to tessera::send() (hvac_drawer/number) while NumberPopup is open.
  class NumberListener {
   public:
    virtual void on_number(JsonObjectConst msg) = 0;

   protected:
    ~NumberListener() = default;
  };
  void set_number_listener(NumberListener *listener) { number_listener_ = listener; }
  void clear_number_listener(const NumberListener *listener) {
    if (number_listener_ == listener) number_listener_ = nullptr;
  }
  void on_message(JsonObjectConst message) override {
    if (trend_listener_) trend_listener_->on_history(message);
    if (select_listener_) select_listener_->on_options(message);
    if (number_listener_) number_listener_->on_number(message);
  }

 private:
  // The picture tile and its card (hvac_display.cpp).
  void add_display();
  SentTap sent_tap_;
  HistoryAsk history_ask_;
  Asker *asker_ = nullptr;
  TrendListener *trend_listener_ = nullptr;
  SelectListener *select_listener_ = nullptr;
  NumberListener *number_listener_ = nullptr;
  uint32_t question_ = 0;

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
