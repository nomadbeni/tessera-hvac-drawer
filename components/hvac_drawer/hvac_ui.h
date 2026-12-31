#pragma once

// Small parts both tiles of the plugin draw with.
#include <cstddef>
#include <cstring>
#include <string>

#include "esphome/components/smart_display/plugin_api.h"
#include "hvac_schema.h"

namespace hvac_drawer {

inline void copy_str(char *dst, size_t dst_sz, const char *src) {
  if (!dst_sz) return;
  if (!src) {
    dst[0] = '\0';
    return;
  }
  std::strncpy(dst, src, dst_sz - 1);
  dst[dst_sz - 1] = '\0';
}

inline void show(lv_obj_t *obj, bool visible) {
  if (!obj) return;
  if (visible) lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

// A key of a popup: a block that takes taps (at least 7 mm high) with its word in the middle.
struct PopupKey {
  lv_obj_t *block = nullptr;
  lv_obj_t *label = nullptr;
  int x = 0, y = 0, w = 0, h = 0;

  void make(lv_obj_t *parent, theme::Role fill, theme::Role ink, const std::string &text) {
    block = tessera::ui::block(parent, fill);
    tessera::ui::takes_taps(block);
    label = tessera::ui::label(block, tessera::Font::BODY_LARGE, ink);
    tessera::ui::set_text(label, text);
    lv_obj_center(label);
  }
  void place(int px_x, int px_y, int px_w, int px_h) {
    x = px_x;
    y = px_y;
    w = px_w;
    h = px_h;
    lv_obj_set_pos(block, x, y);
    lv_obj_set_size(block, w, h);
    lv_obj_center(label);
  }
  // A key whose word and place come later is made in open() all the same (Tessera takes takes_taps() only there), hidden.
  void hide() { show(block, false); }
  void show_as(const std::string &text, theme::Role fill, theme::Role ink) {
    tessera::ui::set_text(label, text);
    lv_obj_center(label);
    paint(fill, ink);
    show(block, true);
  }
  // Its colours again, after a change of look.
  void paint(theme::Role fill, theme::Role ink) {
    tessera::ui::set_fill(block, tessera::Tone::NORMAL, fill);
    tessera::ui::set_color(label, ink);
  }
  bool hit(int px_x, int px_y) const { return in_rect(px_x, px_y, x, y, w, h); }
};

}  // namespace hvac_drawer
