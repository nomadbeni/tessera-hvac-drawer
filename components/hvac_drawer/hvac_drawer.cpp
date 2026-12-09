#include "hvac_drawer.h"

#include <cstring>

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
// Tessera rule 7: every LVGL object is made in init() (a tile's create(), a card's open()) for the full capacity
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
    // A part that takes taps is at least ui::mm(7) across (FIRMWARE_API, ui::takes_taps).
    sym_sz_ = card_mode_ ? tessera::ui::mm(8) : tessera::ui::mm(7);
    bell_sz_ = card_mode_ ? tessera::ui::mm(7) : tessera::ui::mm(5);
    if (bell_sz_ < 18) bell_sz_ = 18;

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

    // 1. Pipes: the pipe and the dashed flow mark over it.
    for (int i = 0; i < MAX_PIPES; ++i) {
      lv_obj_t *ln = lv_line_create(layer_);
      lv_obj_set_style_line_width(ln, pipe_w_, 0);
      lv_obj_set_style_line_opa(ln, LV_OPA_COVER, 0);
      lv_obj_set_style_line_rounded(ln, true, 0);
      lv_obj_remove_flag(ln, LV_OBJ_FLAG_CLICKABLE);
      show(ln, false);
      pipe_ln_[i] = ln;

      lv_obj_t *fln = lv_line_create(layer_);
      int flow_w = pipe_w_ > 2 ? pipe_w_ - 2 : 1;
      lv_obj_set_style_line_width(fln, flow_w, 0);
      lv_obj_set_style_line_opa(fln, LV_OPA_80, 0);
      lv_obj_set_style_line_dash_width(fln, tessera::ui::px(6), 0);
      lv_obj_set_style_line_dash_gap(fln, tessera::ui::px(6), 0);
      lv_obj_set_style_line_rounded(fln, true, 0);
      lv_obj_remove_flag(fln, LV_OBJ_FLAG_CLICKABLE);
      show(fln, false);
      pipe_flow_ln_[i] = fln;
    }

    // 2. Symbols: a key-sized block, its direction mark and its short text.
    for (int i = 0; i < MAX_SYMBOLS; ++i) {
      lv_obj_t *box = tessera::ui::block(layer_, theme::KEY);
      tessera::ui::takes_taps(box);  // only interactive ones stay clickable (layout())
      lv_obj_t *mark = tessera::ui::block(box, theme::INK);
      lv_obj_set_style_bg_opa(mark, LV_OPA_70, 0);
      lv_obj_set_style_radius(mark, 1, 0);
      lv_obj_t *lbl = tessera::ui::label(box, tessera::Font::BODY, theme::INK);
      lv_obj_center(lbl);
      show(box, false);
      sym_box_[i] = box;
      sym_mark_[i] = mark;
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
    const char *raw = opts["schema"] | "";

    SchemaFingerprint fp = schema_fingerprint(raw);
    if (fp != schema_fp_) {
      schema_fp_ = fp;
      layout(raw);
    }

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
    int hit_r = card_mode_ ? tessera::ui::mm(6) : tessera::ui::mm(5);
    int idx = hit_test_symbol(doc_, tap_x, tap_y, width_, height_, pad_, hit_r);
    if (idx < 0) return false;
    const SymbolRec &s = doc_.symbols[idx];
    if (s.entity_idx < 0 || s.entity_idx >= MAX_ENTITIES) return false;
    const char *eid = states_[s.entity_idx].entity_id;
    if (!eid[0]) return false;
    tessera::action("homeassistant.toggle", eid);
    return true;
  }

 private:
  // Places the objects made in init() for a new schema; creates and deletes nothing.
  void layout(const char *raw) {
    doc_ = SchemaDoc{};
    if (!raw[0] || !parse_hvac_schema(raw, doc_)) {
      doc_ = SchemaDoc{};
      show(layer_, false);
      show(status_, true);
      tessera::ui::set_text(status_, plugin_->text(raw[0] ? "bad_schema" : "empty"));
      return;
    }
    show(status_, false);
    show(layer_, true);

    int inner_w = width_ - 2 * pad_;
    int inner_h = height_ - 2 * pad_;

    // 1. Pipes
    for (int i = 0; i < MAX_PIPES; ++i) {
      if (i >= doc_.pipe_count) {
        show(pipe_ln_[i], false);
        show(pipe_flow_ln_[i], false);
        continue;
      }
      const PipeRec &p = doc_.pipes[i];
      for (int k = 0; k < p.pt_count; ++k) {
        line_pts_[i][k].x = static_cast<lv_value_precise_t>(pad_ + (p.pts[k].x * inner_w) / 100);
        line_pts_[i][k].y = static_cast<lv_value_precise_t>(pad_ + (p.pts[k].y * inner_h) / 100);
      }
      lv_line_set_points(pipe_ln_[i], line_pts_[i], p.pt_count);
      lv_line_set_points(pipe_flow_ln_[i], line_pts_[i], p.pt_count);
      // Return-type media are dashed, so the medium is not told by colour alone.
      bool dashed = medium_style(p.med).dashed;
      lv_obj_set_style_line_dash_width(pipe_ln_[i], dashed ? tessera::ui::px(8) : 0, 0);
      lv_obj_set_style_line_dash_gap(pipe_ln_[i], dashed ? tessera::ui::px(4) : 0, 0);
      show(pipe_ln_[i], true);
      show(pipe_flow_ln_[i], false);  // paint_states() shows it while flowing
    }

    // 2. Symbols
    int mark_t = tessera::ui::px(3);
    if (mark_t < 2) mark_t = 2;
    int mark_l = sym_sz_ / 2;
    if (mark_l < 6) mark_l = 6;
    for (int i = 0; i < MAX_SYMBOLS; ++i) {
      lv_obj_t *box = sym_box_[i];
      if (i >= doc_.symbol_count) {
        show(box, false);
        continue;
      }
      const SymbolRec &s = doc_.symbols[i];
      int sx = pad_ + (s.x * inner_w) / 100;
      int sy = pad_ + (s.y * inner_h) / 100;
      int box_w = sym_sz_;
      int box_h = sym_sz_;
      symbol_box_dimensions(s.rot, sym_sz_, box_w, box_h);
      lv_obj_set_size(box, box_w, box_h);
      lv_obj_set_pos(box, sx - box_w / 2, sy - box_h / 2);
      // Only an interactive symbol lights as a key; a tap elsewhere falls through to the tile (opens the card).
      if (s.act == 't' && s.entity_idx >= 0) lv_obj_add_flag(box, LV_OBJ_FLAG_CLICKABLE);
      else lv_obj_remove_flag(box, LV_OBJ_FLAG_CLICKABLE);

      // Directional orientation marker reflecting s.rot (0=0°, 1=90°, 2=180°, 3=270°).
      lv_obj_t *mark = sym_mark_[i];
      switch (s.rot % 4) {
        case 1:  // 90° (bottom)
          lv_obj_set_size(mark, mark_l, mark_t);
          lv_obj_align(mark, LV_ALIGN_BOTTOM_MID, 0, 0);
          break;
        case 2:  // 180° (left)
          lv_obj_set_size(mark, mark_t, mark_l);
          lv_obj_align(mark, LV_ALIGN_LEFT_MID, 0, 0);
          break;
        case 3:  // 270° (top)
          lv_obj_set_size(mark, mark_l, mark_t);
          lv_obj_align(mark, LV_ALIGN_TOP_MID, 0, 0);
          break;
        default:  // 0° (right)
          lv_obj_set_size(mark, mark_t, mark_l);
          lv_obj_align(mark, LV_ALIGN_RIGHT_MID, 0, 0);
          break;
      }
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
      int lx = pad_ + (l.x * inner_w) / 100;
      int ly = pad_ + (l.y * inner_h) / 100;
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
      int bx = pad_ + (b.x * inner_w) / 100;
      int by = pad_ + (b.y * inner_h) / 100;
      lv_obj_set_pos(bell_box_[i], bx - bell_sz_ / 2, by - bell_sz_ / 2);
      tessera::ui::set_text(bell_lbl_[i], "0");
      show(bell_box_[i], true);
    }
  }

  void paint_states() {
    if (!doc_.valid) return;
    lv_color_t ground = tessera::ui::card_color();
    for (int i = 0; i < doc_.pipe_count; ++i) {
      const PipeRec &p = doc_.pipes[i];
      PipeFlow pf = evaluate_pipe_flow(p, states_);
      lv_obj_set_style_line_color(pipe_flow_ln_[i], ground, 0);
      if (pf == PipeFlow::FLOWING) {
        lv_obj_set_style_line_color(pipe_ln_[i], medium_color(p.med), 0);
        lv_obj_set_style_line_opa(pipe_ln_[i], LV_OPA_COVER, 0);
        lv_obj_set_style_line_width(pipe_ln_[i], pipe_w_ + 1, 0);
        show(pipe_flow_ln_[i], true);
      } else if (pf == PipeFlow::IDLE) {
        lv_obj_set_style_line_color(pipe_ln_[i], medium_color(p.med), 0);
        lv_obj_set_style_line_opa(pipe_ln_[i], LV_OPA_50, 0);
        lv_obj_set_style_line_width(pipe_ln_[i], pipe_w_, 0);
        show(pipe_flow_ln_[i], false);
      } else if (pf == PipeFlow::UNAVAILABLE) {
        lv_obj_set_style_line_color(pipe_ln_[i], tessera::ui::color(theme::OFF), 0);
        lv_obj_set_style_line_opa(pipe_ln_[i], LV_OPA_30, 0);
        lv_obj_set_style_line_width(pipe_ln_[i], pipe_w_, 0);
        show(pipe_flow_ln_[i], false);
      } else {
        lv_obj_set_style_line_color(pipe_ln_[i], medium_color(p.med), 0);
        lv_obj_set_style_line_opa(pipe_ln_[i], LV_OPA_COVER, 0);
        lv_obj_set_style_line_width(pipe_ln_[i], pipe_w_, 0);
        show(pipe_flow_ln_[i], false);
      }
    }
    for (int i = 0; i < doc_.symbol_count; ++i) {
      Look lk = evaluate_symbol_look(doc_.symbols[i], states_);
      tessera::ui::set_fill(sym_box_[i], look_tone(lk), theme::KEY);
      tessera::ui::set_fill(sym_mark_[i], tessera::Tone::NORMAL, theme::INK);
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
      char buf[32];
      format_label_text(doc_.labels[i], states_[idx], buf, sizeof(buf));
      tessera::ui::set_text(val_lbl_[i], buf);
    }
    for (int i = 0; i < doc_.bell_count; ++i) {
      int active = 0;
      for (int k = 0; k < doc_.bells[i].count; ++k) {
        int8_t idx = doc_.bells[i].entity_idxs[k];
        if (idx >= 0 && idx < MAX_ENTITIES && is_alarm_active(states_[idx])) active++;
      }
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
  int sym_sz_ = 0;
  int bell_sz_ = 0;
  bool card_mode_ = false;
  SchemaFingerprint schema_fp_;
  SchemaDoc doc_;
  EntityState states_[MAX_ENTITIES];
  lv_point_precise_t line_pts_[MAX_PIPES][MAX_PIPE_PTS] = {};
  lv_obj_t *pipe_ln_[MAX_PIPES] = {};
  lv_obj_t *pipe_flow_ln_[MAX_PIPES] = {};
  lv_obj_t *sym_box_[MAX_SYMBOLS] = {};
  lv_obj_t *sym_mark_[MAX_SYMBOLS] = {};
  lv_obj_t *sym_lbl_[MAX_SYMBOLS] = {};
  lv_obj_t *val_lbl_[MAX_LABELS] = {};
  lv_obj_t *bell_box_[MAX_BELLS] = {};
  lv_obj_t *bell_lbl_[MAX_BELLS] = {};
};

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
