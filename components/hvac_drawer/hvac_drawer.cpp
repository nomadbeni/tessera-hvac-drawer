#include "hvac_drawer.h"

#include <cstdint>
#include <cstring>
#include <string>

namespace hvac_drawer {

namespace {

constexpr const char *SLOT_KEYS[MAX_ENTITIES] = {
    "e1", "e2", "e3", "e4", "e5", "e6", "e7", "e8", "e9", "e10", "e11", "e12",
};

tessera::Tone to_tone(MediumTone tone) {
  switch (tone) {
    case MediumTone::ACCENT: return tessera::Tone::ACCENT;
    case MediumTone::BUSY:   return tessera::Tone::BUSY;
    case MediumTone::ALERT:  return tessera::Tone::ALERT;
    case MediumTone::GOOD:   return tessera::Tone::GOOD;
    default:                 return tessera::Tone::NORMAL;
  }
}

// A pipe's colour in this look: a theme tone (Tessera rule 1), never a colour number.
lv_color_t medium_color(char med) {
  MediumStyle st = medium_style(med);
  if (med == '?') return lv_color_hex(0xFF0000);  // SZÁNDÉKOS SZABÁLYSÉRTÉS (#5 CI-próba), visszavonandó
  return tessera::ui::tone_color(to_tone(st.tone), st.muted ? theme::MUTED : theme::SUBTLE);
}

tessera::Tone look_tone(Look look) {
  switch (look) {
    case Look::RUNNING:     return tessera::Tone::GOOD;
    case Look::HEATING:     return tessera::Tone::ALERT;
    case Look::COOLING:     return tessera::Tone::ACCENT;
    case Look::FAULT:       return tessera::Tone::ALERT;
    case Look::UNAVAILABLE: return tessera::Tone::BUSY;
    default:                return tessera::Tone::NORMAL;
  }
}

// FNV-1a over the schema option, to rebuild only when it really changed.
uint32_t fnv1a(uint32_t h, const char *s) {
  if (!s) return (h ^ 0xFFu) * 16777619u;  // a non-text list item
  for (; *s; ++s) h = (h ^ static_cast<uint8_t>(*s)) * 16777619u;
  return (h ^ 0x1Fu) * 16777619u;  // item separator
}

void copy_str(char *dst, size_t dst_sz, const char *src) {
  if (!dst_sz) return;
  if (!src) {
    dst[0] = '\0';
    return;
  }
  std::strncpy(dst, src, dst_sz - 1);
  dst[dst_sz - 1] = '\0';
}

void show(lv_obj_t *obj, bool visible) {
  if (!obj) return;
  if (visible) lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

// Shared schematic canvas renderer used by both the grid tile and the full-screen card.
// Tessera rule 7: every LVGL object is made in init() (a tile's create(), a card's open()) for the full wire capacity
// (MAX_*); on_state only lays out, shows, hides and repaints them.
class SchematicView {
 public:
  void init(lv_obj_t *parent, int width, int height, const tessera::Plugin *plugin, bool card_mode) {
    parent_ = parent;
    width_ = width;
    height_ = height;
    plugin_ = plugin;
    card_mode_ = card_mode;
    pad_ = card_mode ? tessera::ui::px(14) : tessera::ui::px(8);
    pipe_w_ = card_mode_ ? tessera::ui::px(4) : tessera::ui::px(3);
    bell_sz_ = card_mode_ ? tessera::ui::mm(7) : tessera::ui::mm(5);
    if (bell_sz_ < 18) bell_sz_ = 18;
    mark_t_ = tessera::ui::px(3);
    if (mark_t_ < 2) mark_t_ = 2;

    status_ = tessera::ui::label(parent_, tessera::Font::BODY, theme::MUTED);
    lv_obj_set_width(status_, width_ - 2 * pad_);
    lv_obj_align(status_, LV_ALIGN_CENTER, 0, 0);
    tessera::ui::set_text(status_, plugin_->text("empty"));

    layer_ = lv_obj_create(parent_);
    lv_obj_remove_style_all(layer_);
    lv_obj_set_size(layer_, width_, height_);
    lv_obj_set_pos(layer_, 0, 0);
    lv_obj_remove_flag(layer_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(layer_, LV_OBJ_FLAG_SCROLLABLE);
    show(layer_, false);

    // 1. Pipes: one line each; flow is told by its width and opacity (paint_states()).
    for (int i = 0; i < MAX_PIPES; ++i) {
      lv_obj_t *ln = lv_line_create(layer_);
      lv_obj_set_style_line_width(ln, pipe_w_, 0);
      lv_obj_set_style_line_opa(ln, LV_OPA_COVER, 0);
      lv_obj_set_style_line_rounded(ln, true, 0);
      lv_obj_remove_flag(ln, LV_OBJ_FLAG_CLICKABLE);
      show(ln, false);
      pipe_ln_[i] = ln;
    }

    // 2. Symbols: a key block (its direction mark is one side of its border) and its short text. Every box takes taps
    // here, in create()/open() (FIRMWARE_API, ui::takes_taps); layout() leaves only the interactive ones clickable.
    for (int i = 0; i < MAX_SYMBOLS; ++i) {
      lv_obj_t *box = tessera::ui::block(layer_, theme::KEY);
      tessera::ui::takes_taps(box);
      lv_obj_set_style_border_width(box, mark_t_, 0);
      lv_obj_set_style_border_opa(box, LV_OPA_70, 0);
      lv_obj_set_style_border_side(box, LV_BORDER_SIDE_RIGHT, 0);
      lv_obj_t *lbl = tessera::ui::label(box, tessera::Font::BODY, theme::INK);
      lv_obj_center(lbl);
      show(box, false);
      sym_box_[i] = box;
      sym_lbl_[i] = lbl;
    }

    // 3. Value labels.
    for (int i = 0; i < MAX_LABELS; ++i) {
      lv_obj_t *lbl = tessera::ui::label(layer_, tessera::Font::BODY, theme::INK);
      show(lbl, false);
      val_lbl_[i] = lbl;
    }

    // 4. Bells.
    for (int i = 0; i < MAX_BELLS; ++i) {
      lv_obj_t *box = tessera::ui::block(layer_, theme::KEY);
      lv_obj_set_size(box, bell_sz_, bell_sz_);
      lv_obj_t *lbl = tessera::ui::label(box, tessera::Font::BODY, theme::INK);
      lv_obj_center(lbl);
      show(box, false);
      bell_box_[i] = box;
      bell_lbl_[i] = lbl;
    }
  }

  void update(JsonObjectConst data) {
    JsonObjectConst opts = data["options"];
    load_schema(opts["schema"]);

    JsonObjectConst entities = data["entities"];
    for (int i = 0; i < MAX_ENTITIES; ++i) {
      EntityState &st = states_[i];
      copy_str(st.entity_id, sizeof(st.entity_id), opts[SLOT_KEYS[i]] | "");
      JsonObjectConst e = entities[SLOT_KEYS[i]];
      st.present = !e.isNull();
      copy_str(st.state, sizeof(st.state), e["state"] | "");
      JsonObjectConst attrs = e["attributes"];
      copy_str(st.unit, sizeof(st.unit), attrs["unit_of_measurement"] | "");
      copy_str(st.device_class, sizeof(st.device_class), attrs["device_class"] | "");
      copy_str(st.hvac_action, sizeof(st.hvac_action), attrs["hvac_action"] | "");
    }
    paint_states();
  }

  void on_theme() {
    paint_states();
  }

  // Returns true if tap hit an interactive symbol and fired a HA toggle action.
  bool handle_tap(int tap_x, int tap_y) const {
    if (!doc_.valid) return false;
    // The drawn symbol rectangle plus a small finger margin, same uniform, centred
    // mapping as the drawing (issue #4).
    int idx = hit_test_symbol(doc_, vp_, tap_x, tap_y, sym_sz_, tessera::ui::mm(2));
    if (idx < 0) return false;
    const SymbolRec &s = doc_.symbols[idx];
    if (s.entity_idx < 0 || s.entity_idx >= MAX_ENTITIES) return false;
    const char *eid = states_[s.entity_idx].entity_id;
    if (!eid[0]) return false;
    tessera::action("homeassistant.toggle", eid);
    return true;
  }

 private:
  // The schema option is a text list (multiple: 16, issue #2): its items are joined in
  // order. A plain text (not a list) is taken as an already joined schema, as the
  // reference parser does. Lays out again only when the option changed (FNV-1a over it).
  void load_schema(JsonVariantConst sv) {
    const char *chunks[MAX_CHUNKS] = {};
    int count = 0;
    uint32_t h = 2166136261u;
    bool is_list = sv.is<JsonArrayConst>();
    const char *plain = nullptr;
    if (is_list) {
      for (JsonVariantConst item : sv.as<JsonArrayConst>()) {
        const char *t = item.is<const char *>() ? item.as<const char *>() : nullptr;
        if (count < MAX_CHUNKS) chunks[count] = t;
        ++count;
        h = fnv1a(h, t);
      }
    } else {
      plain = sv.is<const char *>() ? sv.as<const char *>() : "";
      h = fnv1a(h ^ 0x5Au, plain);
    }
    if (schema_loaded_ && h == schema_hash_ && count == schema_count_) return;
    schema_loaded_ = true;
    schema_hash_ = h;
    schema_count_ = count;

    // The joined text is only needed while parsing: a PSRAM buffer (tessera::List) for
    // this call, not a member, so it is no part of what the tile keeps (rule 8).
    tessera::List<char> scratch(SCHEMA_BUF_BYTES, '\0');
    if (is_list) {
      parse_schema_chunks(chunks, count, scratch.data(), scratch.size(), doc_);
    } else if (std::strlen(plain) >= scratch.size()) {
      doc_ = SchemaDoc{};
      doc_.error = ParseError::TOO_BIG;
    } else {
      copy_str(scratch.data(), scratch.size(), plain);
      parse_schema(scratch.data(), doc_);
    }
    layout();
  }

  // Places the objects made in init() for a new schema; creates and deletes nothing.
  void layout() {
    if (!doc_.valid) {
      // Nothing is drawn for an invalid schema; the status line says why (error code
      // as in docs/TESSERA.md, so it can be looked up).
      show(layer_, false);
      show(status_, true);
      if (doc_.error == ParseError::EMPTY) {
        tessera::ui::set_text(status_, plugin_->text("empty"));
      } else if (doc_.error == ParseError::LEGACY_V1) {
        tessera::ui::set_text(status_, plugin_->text("legacy_v1"));
      } else {
        std::string msg = plugin_->text("bad_schema");
        msg += " (";
        msg += parse_error_code(doc_.error);
        msg += ")";
        tessera::ui::set_text(status_, msg.c_str());
      }
      return;
    }
    show(status_, false);
    show(layer_, true);

    // One uniform scale from the drawing's aspect ratio, centred (issue #4).
    vp_ = fit_viewport(doc_.ratio, width_, height_, pad_);

    // 1. Pipes
    for (int i = 0; i < MAX_PIPES; ++i) {
      if (i >= doc_.pipe_count) {
        show(pipe_ln_[i], false);
        continue;
      }
      const PipeRec &p = doc_.pipes[i];
      for (int k = 0; k < p.pt_count; ++k) {
        line_pts_[i][k].x = static_cast<lv_value_precise_t>(map_x(vp_, p.pts[k].x));
        line_pts_[i][k].y = static_cast<lv_value_precise_t>(map_y(vp_, p.pts[k].y));
      }
      lv_line_set_points(pipe_ln_[i], line_pts_[i], p.pt_count);
      // Return-type media are dashed, so the medium is not told by colour alone.
      bool dashed = medium_style(p.med).dashed;
      lv_obj_set_style_line_dash_width(pipe_ln_[i], dashed ? tessera::ui::px(8) : 0, 0);
      lv_obj_set_style_line_dash_gap(pipe_ln_[i], dashed ? tessera::ui::px(4) : 0, 0);
      show(pipe_ln_[i], true);
    }

    // 2. Symbols
    // Symbol size follows the drawing scale, never below a touch-friendly minimum
    // (a part that takes taps is at least ui::mm(7) across).
    int sym_min = card_mode_ ? tessera::ui::mm(8) : tessera::ui::mm(7);
    int sym_max = card_mode_ ? tessera::ui::mm(14) : tessera::ui::mm(10);
    int sym_sz = symbol_size_px(vp_, sym_min, sym_max);
    if (sym_sz < 20) sym_sz = 20;
    sym_sz_ = sym_sz;
    for (int i = 0; i < MAX_SYMBOLS; ++i) {
      lv_obj_t *box = sym_box_[i];
      if (i >= doc_.symbol_count) {
        show(box, false);
        continue;
      }
      const SymbolRec &s = doc_.symbols[i];
      int sx = map_x(vp_, s.x);
      int sy = map_y(vp_, s.y);
      int box_w = sym_sz;
      int box_h = sym_sz;
      symbol_box_dimensions(s.rot, sym_sz, box_w, box_h);
      lv_obj_set_size(box, box_w, box_h);
      lv_obj_set_pos(box, sx - box_w / 2, sy - box_h / 2);
      // Only an interactive symbol lights as a key; a tap elsewhere falls through to the tile (opens the card).
      if (s.act == 't' && s.entity_idx >= 0) lv_obj_add_flag(box, LV_OBJ_FLAG_CLICKABLE);
      else lv_obj_remove_flag(box, LV_OBJ_FLAG_CLICKABLE);

      // Direction mark reflecting s.rot (0=0° right, 1=90° bottom, 2=180° left, 3=270° top): that side of the border.
      static const lv_border_side_t SIDES[4] = {LV_BORDER_SIDE_RIGHT, LV_BORDER_SIDE_BOTTOM, LV_BORDER_SIDE_LEFT,
                                                LV_BORDER_SIDE_TOP};
      lv_obj_set_style_border_side(box, SIDES[s.rot % 4], 0);
      tessera::ui::set_text(sym_lbl_[i], plugin_->text(symbol_text_key(s.kind)));
      show(box, true);
    }

    // 3. Labels
    for (int i = 0; i < MAX_LABELS; ++i) {
      if (i >= doc_.label_count) {
        show(val_lbl_[i], false);
        continue;
      }
      const LabelRec &l = doc_.labels[i];
      int lx = map_x(vp_, l.x);
      int ly = map_y(vp_, l.y);
      lv_obj_set_pos(val_lbl_[i], lx - tessera::ui::px(18), ly - tessera::ui::line_height(tessera::Font::BODY) / 2);
      tessera::ui::set_text(val_lbl_[i], "-");
      show(val_lbl_[i], true);
    }

    // 4. Bells
    for (int i = 0; i < MAX_BELLS; ++i) {
      if (i >= doc_.bell_count) {
        show(bell_box_[i], false);
        continue;
      }
      const BellRec &b = doc_.bells[i];
      int bx = map_x(vp_, b.x);
      int by = map_y(vp_, b.y);
      lv_obj_set_pos(bell_box_[i], bx - bell_sz_ / 2, by - bell_sz_ / 2);
      tessera::ui::set_text(bell_lbl_[i], "0");
      show(bell_box_[i], true);
    }
  }

  void paint_states() {
    if (!doc_.valid) return;
    for (int i = 0; i < doc_.pipe_count; ++i) {
      const PipeRec &p = doc_.pipes[i];
      PipeFlow pf = evaluate_pipe_flow(p, states_);
      if (pf == PipeFlow::FLOWING) {
        lv_obj_set_style_line_color(pipe_ln_[i], medium_color(p.med), 0);
        lv_obj_set_style_line_opa(pipe_ln_[i], LV_OPA_COVER, 0);
        lv_obj_set_style_line_width(pipe_ln_[i], pipe_w_ + 2, 0);
      } else if (pf == PipeFlow::IDLE) {
        lv_obj_set_style_line_color(pipe_ln_[i], medium_color(p.med), 0);
        lv_obj_set_style_line_opa(pipe_ln_[i], LV_OPA_50, 0);
        lv_obj_set_style_line_width(pipe_ln_[i], pipe_w_, 0);
      } else if (pf == PipeFlow::UNAVAILABLE) {
        lv_obj_set_style_line_color(pipe_ln_[i], tessera::ui::color(theme::OFF), 0);
        lv_obj_set_style_line_opa(pipe_ln_[i], LV_OPA_30, 0);
        lv_obj_set_style_line_width(pipe_ln_[i], pipe_w_, 0);
      } else {
        lv_obj_set_style_line_color(pipe_ln_[i], medium_color(p.med), 0);
        lv_obj_set_style_line_opa(pipe_ln_[i], LV_OPA_COVER, 0);
        lv_obj_set_style_line_width(pipe_ln_[i], pipe_w_, 0);
      }
    }
    lv_color_t mark = tessera::ui::color(theme::INK);
    for (int i = 0; i < doc_.symbol_count; ++i) {
      Look lk = evaluate_symbol_look(doc_.symbols[i], states_);
      tessera::ui::set_fill(sym_box_[i], look_tone(lk), theme::KEY);
      lv_obj_set_style_border_color(sym_box_[i], mark, 0);
      if (lk == Look::FAULT) {
        tessera::ui::set_text(sym_lbl_[i], "!");
      } else if (lk == Look::UNAVAILABLE) {
        tessera::ui::set_text(sym_lbl_[i], "?");
      } else {
        tessera::ui::set_text(sym_lbl_[i], plugin_->text(symbol_text_key(doc_.symbols[i].kind)));
      }
    }
    for (int i = 0; i < doc_.label_count; ++i) {
      int8_t idx = doc_.labels[i].entity_idx;
      if (idx < 0 || idx >= MAX_ENTITIES) continue;
      char buf[64];
      format_label_text(doc_.labels[i], states_[idx], buf, sizeof(buf));
      tessera::ui::set_text(val_lbl_[i], buf);
    }
    for (int i = 0; i < doc_.bell_count; ++i) {
      // Counts real alarms, and unavailable entities when the bell has ",u".
      int active = bell_active_count(doc_.bells[i], states_);
      tessera::ui::set_fill(bell_box_[i], active > 0 ? tessera::Tone::ALERT : tessera::Tone::NORMAL, theme::KEY);
      char buf[12];
      if (active > 0) std::snprintf(buf, sizeof(buf), "!%d", active);
      else std::snprintf(buf, sizeof(buf), "0");
      tessera::ui::set_text(bell_lbl_[i], buf);
    }
  }

  lv_obj_t *parent_ = nullptr;
  lv_obj_t *status_ = nullptr;
  lv_obj_t *layer_ = nullptr;
  const tessera::Plugin *plugin_ = nullptr;
  int width_ = 0;
  int height_ = 0;
  int pad_ = 8;
  int pipe_w_ = 3;
  int bell_sz_ = 18;
  int mark_t_ = 2;
  bool card_mode_ = false;
  bool schema_loaded_ = false;
  uint32_t schema_hash_ = 0;
  int schema_count_ = 0;
  SchemaDoc doc_;
  Viewport vp_;
  int sym_sz_ = 20;
  EntityState states_[MAX_ENTITIES];
  lv_point_precise_t line_pts_[MAX_PIPES][MAX_PIPE_PTS] = {};
  lv_obj_t *pipe_ln_[MAX_PIPES] = {};
  lv_obj_t *sym_box_[MAX_SYMBOLS] = {};
  lv_obj_t *sym_lbl_[MAX_SYMBOLS] = {};
  lv_obj_t *val_lbl_[MAX_LABELS] = {};
  lv_obj_t *bell_box_[MAX_BELLS] = {};
  lv_obj_t *bell_lbl_[MAX_BELLS] = {};

};

// Rule 8: what the view keeps on the chip stays within the estimate the manifest's `memory` is held to
// (estimated_view_bytes(), tests/test_schema.cpp).
#if UINTPTR_MAX == 0xFFFFFFFFu  // a 32-bit chip, the figures' own (CHIP_POINTER_BYTES)
static_assert(sizeof(SchematicView) <= static_cast<size_t>(view_member_bytes()),
              "SchematicView outgrew view_member_bytes(): raise the estimate and the manifest's memory");
#endif

class HvacTile : public tessera::Tile {
 public:
  explicit HvacTile(HvacDrawerPlugin *plugin) : plugin_(plugin) {}

  void create(const tessera::TileContext &c) override {
    tile_index_ = c.tile;
    copy_str(entity_, sizeof(entity_), c.entity);
    view_.init(c.parent, c.width, c.height, plugin_, false);
  }

  void on_state(JsonObjectConst data) override { view_.update(data); }
  void on_theme() override { view_.on_theme(); }

  void on_tap() override {
    auto pt = tessera::tap_point();
    if (!view_.handle_tap(pt.x, pt.y)) {
      tessera::open_card(plugin_->plugin_id(), "detail", entity_, tile_index_);
    }
  }

 private:
  HvacDrawerPlugin *plugin_;
  int tile_index_ = -1;
  char entity_[64] = {};
  SchematicView view_;
};

class HvacCard : public tessera::Card {
 public:
  explicit HvacCard(HvacDrawerPlugin *plugin) : plugin_(plugin) {}

  void open(const tessera::CardContext &c) override {
    view_.init(c.parent, c.width, c.height, plugin_, true);
  }

  void on_state(JsonObjectConst data) override { view_.update(data); }
  void on_theme() override { view_.on_theme(); }

  void on_tap() override {
    auto pt = tessera::tap_point();
    view_.handle_tap(pt.x, pt.y);
  }

 private:
  HvacDrawerPlugin *plugin_;
  SchematicView view_;
};

}  // namespace

void HvacDrawerPlugin::setup() {
  add_tile("schematic", [this]() { return new HvacTile(this); });
  add_card("detail", [this]() { return new HvacCard(this); }, true);
}

}  // namespace hvac_drawer
