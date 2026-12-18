#include "hvac_drawer.h"

#include <cstdint>
#include <cstring>
#include <string>

namespace hvac_drawer {

namespace {

constexpr const char *SLOT_KEYS[MAX_ENTITIES] = {
    "e1", "e2", "e3", "e4", "e5", "e6", "e7", "e8", "e9", "e10", "e11", "e12", "e13", "e14", "e15", "e16", "e17", "e18",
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

// What a tap on the drawing hit.
struct TapHit {
  int symbol = -1;  // an interactive symbol (act "t" with an entity)
  int bell = -1;
};

// Shared schematic canvas renderer used by both the grid tile and the full-screen card.
// Tessera rule 7: every LVGL object is made in init() (a tile's create(), a card's open()) for the full wire capacity
// (MAX_*); on_state and on_tick only lay out, show, hide and repaint them. Symbols and bells are blocks whose picture is
// drawn by a draw callback from constant tables (issue #6), so a drawing costs no object of its own.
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
    // A bell takes taps (its alarm list): at least 7 mm across, as every key.
    bell_sz_ = card_mode_ ? tessera::ui::mm(8) : tessera::ui::mm(7);
    if (bell_sz_ < 20) bell_sz_ = 20;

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

    // 1. Pipes: one line each; flow is told by its width, opacity and (animated) dash (paint_pipes()).
    for (int i = 0; i < MAX_PIPES; ++i) {
      lv_obj_t *ln = lv_line_create(layer_);
      lv_obj_set_style_line_width(ln, pipe_w_, 0);
      lv_obj_set_style_line_opa(ln, LV_OPA_COVER, 0);
      lv_obj_set_style_line_rounded(ln, true, 0);
      lv_obj_remove_flag(ln, LV_OBJ_FLAG_CLICKABLE);
      show(ln, false);
      pipe_ln_[i] = ln;
    }

    // 2. Symbols: a key block whose drawing comes from draw_part(). Every block takes taps here, in create()/open()
    // (FIRMWARE_API, ui::takes_taps); layout() leaves only the interactive ones clickable.
    for (int i = 0; i < MAX_SYMBOLS; ++i) {
      lv_obj_t *box = tessera::ui::block(layer_, theme::KEY);
      tessera::ui::takes_taps(box);
      lv_obj_add_event_cb(box, &SchematicView::draw_cb, LV_EVENT_DRAW_MAIN_END, this);
      show(box, false);
      sym_box_[i] = box;
    }

    // 3. Value labels.
    for (int i = 0; i < MAX_LABELS; ++i) {
      lv_obj_t *lbl = tessera::ui::label(layer_, tessera::Font::BODY, theme::INK);
      show(lbl, false);
      val_lbl_[i] = lbl;
    }

    // 4. Bells: a key block with a drawn bell, and the count of its alarms while there are any.
    for (int i = 0; i < MAX_BELLS; ++i) {
      lv_obj_t *box = tessera::ui::block(layer_, theme::KEY);
      tessera::ui::takes_taps(box);
      lv_obj_set_size(box, bell_sz_, bell_sz_);
      lv_obj_add_event_cb(box, &SchematicView::draw_cb, LV_EVENT_DRAW_MAIN_END, this);
      show(box, false);
      bell_box_[i] = box;
    }
  }

  // The tile's options (schema, animate, confirm, e1..e18): Tessera gives them to Tile::create() only
  // (TileContext.options), never in on_state's data, and a card gets none of its own (HvacDrawerPlugin::options_of).
  void set_options(JsonObjectConst opts) {
    load_schema(opts["schema"]);
    animate_ = opts["animate"] | false;
    confirm_ = opts["confirm"] | false;
    for (int i = 0; i < MAX_ENTITIES; ++i) {
      copy_str(states_[i].entity_id, sizeof(states_[i].entity_id), opts[SLOT_KEYS[i]] | "");
    }
    paint_states();
  }

  // The tile's data (on_state): the chosen entities under entities.<option id>, each {state, name, attributes}.
  void update(JsonObjectConst data) {
    JsonObjectConst entities = data["entities"];
    for (int i = 0; i < MAX_ENTITIES; ++i) read_entity(entities[SLOT_KEYS[i]], states_[i]);
    paint_states();
  }

  // Once a second (on_tick): the flow animation's step, when the tile's `animate` option is on.
  void tick() {
    if (!animate_ || !doc_.valid) return;
    ++anim_phase_;
    paint_pipes();
  }

  void on_theme() {
    paint_states();
  }

  // What a tap at (tap_x, tap_y) hit: an interactive symbol (the drawn box plus a small finger margin, the same uniform,
  // centred mapping as the drawing, issue #4) before a bell.
  TapHit hit(int tap_x, int tap_y) const {
    TapHit h;
    if (!doc_.valid) return h;
    int idx = hit_test_symbol(doc_, vp_, tap_x, tap_y, sym_sz_, tessera::ui::mm(2), tap_min_);
    if (idx >= 0) {
      const SymbolRec &s = doc_.symbols[idx];
      if (s.entity_idx >= 0 && s.entity_idx < MAX_ENTITIES && states_[s.entity_idx].entity_id[0]) h.symbol = idx;
      return h;
    }
    h.bell = hit_test_bell(doc_, vp_, tap_x, tap_y, bell_sz_, tessera::ui::mm(1));
    return h;
  }

  const SchemaDoc &doc() const { return doc_; }
  const EntityState *states() const { return states_; }
  bool confirm() const { return confirm_; }

  // An entity of the tile's data (`entities.<slot>`) into a state: shared with the popups, which hear the same data.
  static void read_entity(JsonObjectConst e, EntityState &st) {
    st.present = !e.isNull();
    copy_str(st.state, sizeof(st.state), e["state"] | "");
    JsonObjectConst attrs = e["attributes"];
    copy_str(st.unit, sizeof(st.unit), attrs["unit_of_measurement"] | "");
    copy_str(st.device_class, sizeof(st.device_class), attrs["device_class"] | "");
    copy_str(st.hvac_action, sizeof(st.hvac_action), attrs["hvac_action"] | "");
    JsonVariantConst pos = attrs["current_position"];
    st.position = clamp_position(pos.is<double>() ? pos.as<double>() : 0.0, pos.is<double>());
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
      show(pipe_ln_[i], true);
    }

    // 2. Symbols
    // A v3 symbol has its own size from the schema, so the pipes meet its edge; a v2 one the nominal size, which
    // follows the drawing scale. Either never goes below a touch-friendly minimum when it takes taps (a part that takes
    // taps is at least ui::mm(7) across), nor below a readable one otherwise (symbol_box_px()).
    int sym_min = card_mode_ ? tessera::ui::mm(8) : tessera::ui::mm(7);
    int sym_max = card_mode_ ? tessera::ui::mm(14) : tessera::ui::mm(10);
    int sym_sz = symbol_size_px(vp_, sym_min, sym_max);
    if (sym_sz < 20) sym_sz = 20;
    sym_sz_ = sym_sz;
    tap_min_ = sym_min;
    int look_min = card_mode_ ? tessera::ui::mm(5) : tessera::ui::mm(4);
    for (int i = 0; i < MAX_SYMBOLS; ++i) {
      lv_obj_t *box = sym_box_[i];
      if (i >= doc_.symbol_count) {
        show(box, false);
        continue;
      }
      const SymbolRec &s = doc_.symbols[i];
      int sx = map_x(vp_, s.x);
      int sy = map_y(vp_, s.y);
      bool tappable = s.act == 't' && s.entity_idx >= 0;
      int box_w = sym_sz;
      int box_h = sym_sz;
      symbol_box_px(s, vp_.dw, vp_.dh, sym_sz, tappable ? tap_min_ : look_min, box_w, box_h);
      lv_obj_set_size(box, box_w, box_h);
      lv_obj_set_pos(box, sx - box_w / 2, sy - box_h / 2);
      // Only an interactive symbol lights as a key; a tap elsewhere falls through to the tile (opens the card).
      if (tappable) lv_obj_add_flag(box, LV_OBJ_FLAG_CLICKABLE);
      else lv_obj_remove_flag(box, LV_OBJ_FLAG_CLICKABLE);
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
      show(bell_box_[i], true);
    }
  }

  void paint_pipes() {
    for (int i = 0; i < doc_.pipe_count; ++i) {
      const PipeRec &p = doc_.pipes[i];
      PipeFlow pf = evaluate_pipe_flow(p, states_);
      // Return-type media are dashed, so the medium is not told by colour alone; a flowing pipe steps its dash once a
      // second while the animation is on.
      Dash d = pipe_dash(medium_style(p.med).dashed, pf, animate_, anim_phase_, tessera::ui::px(1));
      lv_obj_set_style_line_dash_width(pipe_ln_[i], d.width, 0);
      lv_obj_set_style_line_dash_gap(pipe_ln_[i], d.gap, 0);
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
    paint_pipes();
    for (int i = 0; i < doc_.symbol_count; ++i) {
      // The block stays on the neutral key fill, so its drawing always has contrast (a toned fill swallowed the ink);
      // the state tones the drawing and a frame, and a frame shows only while the symbol is active (running, heating,
      // cooling), so the state is told by shape as well as by colour. Fault and unknown also get a mark (draw_part()).
      Look lk = evaluate_symbol_look(doc_.symbols[i], states_);
      tessera::ui::set_fill(sym_box_[i], tessera::Tone::NORMAL, theme::KEY);
      bool active = lk == Look::RUNNING || lk == Look::HEATING || lk == Look::COOLING;
      bool framed = active || lk == Look::FAULT;
      lv_obj_set_style_border_color(sym_box_[i], tessera::ui::tone_color(look_tone(lk), theme::INK), 0);
      lv_obj_set_style_border_opa(sym_box_[i], LV_OPA_COVER, 0);
      lv_obj_set_style_border_width(sym_box_[i], framed ? tessera::ui::px(2) : 0, 0);
      lv_obj_invalidate(sym_box_[i]);  // its drawing (marks, position) follows the states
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
      lv_obj_invalidate(bell_box_[i]);
    }
  }

  // ---- Drawing (issue #6) ----

  static void draw_cb(lv_event_t *e) {
    auto *view = static_cast<SchematicView *>(lv_event_get_user_data(e));
    auto *obj = static_cast<lv_obj_t *>(lv_event_get_current_target(e));
    lv_layer_t *layer = lv_event_get_layer(e);
    if (view && obj && layer) view->draw_part(obj, layer);
  }

  void draw_part(lv_obj_t *obj, lv_layer_t *layer) const {
    if (!doc_.valid) return;
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    lv_color_t ink = tessera::ui::color(theme::INK);
    for (int i = 0; i < doc_.symbol_count; ++i) {
      if (sym_box_[i] != obj) continue;
      const SymbolRec &s = doc_.symbols[i];
      Look lk = evaluate_symbol_look(s, states_);
      // The drawing takes the state's tone on the neutral key fill (paint_states()); a fault or an unknown state is
      // told by a mark as well, so not by colour alone.
      lv_color_t tone = tessera::ui::tone_color(look_tone(lk), theme::INK);
      bool marked = lk == Look::FAULT || lk == Look::UNAVAILABLE;
      draw_glyph(layer, a, symbol_glyph(s.kind), s.rot, tone, marked ? LV_OPA_40 : LV_OPA_COVER);
      if (marked) draw_text(layer, a, lk == Look::FAULT ? "!" : "?", ink);
      if (!marked && symbol_has_position(s.kind) && s.entity_idx >= 0 && s.entity_idx < MAX_ENTITIES) {
        int pos = entity_position(states_[s.entity_idx]);
        if (pos >= 0) draw_position(layer, a, pos, tone);
      }
      return;
    }
    for (int i = 0; i < doc_.bell_count; ++i) {
      if (bell_box_[i] != obj) continue;
      int active = bell_active_count(doc_.bells[i], states_);
      draw_glyph(layer, a, bell_glyph(), 0, ink, active > 0 ? LV_OPA_40 : LV_OPA_COVER);
      if (active > 0) draw_text(layer, a, bell_count_text(active), ink);  // never a "0" on a quiet bell
      return;
    }
  }

  static void draw_glyph(lv_layer_t *layer, const lv_area_t &a, Glyph g, uint8_t rot, lv_color_t color, lv_opa_t opa) {
    int w = lv_area_get_width(&a);
    int h = lv_area_get_height(&a);
    int side = w < h ? w : h;
    int cx = a.x1 + w / 2;
    int cy = a.y1 + h / 2;
    int stroke = side / 16;
    if (stroke < 1) stroke = 1;
    // Lines and rectangles: per axis (sx along x, sy along y) unless the glyph has a round part (glyph_keeps_aspect()).
    bool keep = glyph_keeps_aspect(g);
    int sx = keep ? side : w;
    int sy = keep ? side : h;
    for (int k = 0; k < g.count; ++k) {
      const GlyphPrim &p = g.prims[k];
      int x1, y1, x2, y2;
      rotate_glyph_point(rot, p.a, p.b, x1, y1);
      rotate_glyph_point(rot, p.c, p.d, x2, y2);
      if (p.op == GlyphOp::LINE) {
        lv_draw_line_dsc_t d;
        lv_draw_line_dsc_init(&d);
        d.color = color;
        d.opa = opa;
        d.width = stroke;
        d.round_start = 1;
        d.round_end = 1;
        d.p1.x = cx + glyph_scale_px(x1, sx);
        d.p1.y = cy + glyph_scale_px(y1, sy);
        d.p2.x = cx + glyph_scale_px(x2, sx);
        d.p2.y = cy + glyph_scale_px(y2, sy);
        lv_draw_line(layer, &d);
      } else if (p.op == GlyphOp::RECT) {
        lv_draw_rect_dsc_t d;
        lv_draw_rect_dsc_init(&d);
        d.bg_opa = LV_OPA_TRANSP;
        d.border_color = color;
        d.border_opa = opa;
        d.border_width = stroke;
        d.radius = stroke;
        lv_area_t r;
        r.x1 = cx + glyph_scale_px(x1 < x2 ? x1 : x2, sx);
        r.x2 = cx + glyph_scale_px(x1 < x2 ? x2 : x1, sx);
        r.y1 = cy + glyph_scale_px(y1 < y2 ? y1 : y2, sy);
        r.y2 = cy + glyph_scale_px(y1 < y2 ? y2 : y1, sy);
        lv_draw_rect(layer, &d, &r);
      } else {
        // CIRCLE and ARC: the centre turns with the symbol; an arc's start turns by rot quarter turns.
        int ax, ay;
        rotate_glyph_point(rot, p.a, p.b, ax, ay);
        lv_draw_arc_dsc_t d;
        lv_draw_arc_dsc_init(&d);
        d.color = color;
        d.opa = opa;
        d.width = stroke;
        d.center.x = cx + glyph_scale_px(ax, side);
        d.center.y = cy + glyph_scale_px(ay, side);
        int r = glyph_scale_px(p.c, side);
        d.radius = static_cast<uint16_t>(r < 1 ? 1 : r);
        if (p.op == GlyphOp::CIRCLE) {
          d.start_angle = 0;
          d.end_angle = 360;
        } else {
          int start = (p.d * 45 + (rot % 4) * 90) % 360;
          d.start_angle = start;
          d.end_angle = start + 180;
        }
        lv_draw_arc(layer, &d);
      }
    }
  }

  // A one- or two-character mark in the middle of a part ("!", "?", a bell's count): constant texts only, so the
  // deferred draw task never reads a text that is gone.
  static void draw_text(lv_layer_t *layer, const lv_area_t &a, const char *text, lv_color_t color) {
    if (!text || !text[0]) return;
    const lv_font_t *font = tessera::ui::font(tessera::Font::BODY);
    if (!font) return;
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.font = font;
    d.color = color;
    d.text = text;
    d.align = LV_TEXT_ALIGN_CENTER;
    int lh = lv_font_get_line_height(font);
    lv_area_t r = a;
    r.y1 = a.y1 + (lv_area_get_height(&a) - lh) / 2;
    r.y2 = r.y1 + lh - 1;
    lv_draw_label(layer, &d, &r);
  }

  // A valve's or damper's opening as a bar along the block's lower edge: its track, and the part that is open.
  static void draw_position(lv_layer_t *layer, const lv_area_t &a, int pos, lv_color_t color) {
    int w = lv_area_get_width(&a);
    int h = lv_area_get_height(&a);
    int inset = tessera::ui::px(3);
    int bar_h = h / 8;
    if (bar_h < 2) bar_h = 2;
    int track_w = w - 2 * inset;
    if (track_w < 4) return;
    lv_area_t track;
    track.x1 = a.x1 + inset;
    track.x2 = track.x1 + track_w - 1;
    track.y2 = a.y2 - inset / 2;
    track.y1 = track.y2 - bar_h + 1;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = color;
    d.bg_opa = LV_OPA_30;
    d.radius = 0;
    lv_draw_rect(layer, &d, &track);
    if (pos <= 0) return;
    lv_area_t fill = track;
    fill.x2 = track.x1 + (track_w * pos) / 100 - 1;
    if (fill.x2 < fill.x1) fill.x2 = fill.x1;
    d.bg_opa = LV_OPA_COVER;
    lv_draw_rect(layer, &d, &fill);
  }

  lv_obj_t *parent_ = nullptr;
  lv_obj_t *status_ = nullptr;
  lv_obj_t *layer_ = nullptr;
  const tessera::Plugin *plugin_ = nullptr;
  int width_ = 0;
  int height_ = 0;
  int pad_ = 8;
  int pipe_w_ = 3;
  int bell_sz_ = 20;
  int sym_sz_ = 20;
  int tap_min_ = 20;  // the smallest side of a tappable symbol's box, the same in layout() and hit()
  uint32_t schema_hash_ = 0;
  int schema_count_ = 0;
  Viewport vp_;
  bool card_mode_ = false;
  bool schema_loaded_ = false;
  bool animate_ = false;  // the tile's `animate` option: flowing pipes step their dash once a second
  bool confirm_ = false;  // the tile's `confirm` option: a switch asks first (a popup)
  uint8_t anim_phase_ = 0;
  SchemaDoc doc_;
  EntityState states_[MAX_ENTITIES];
  lv_point_precise_t line_pts_[MAX_PIPES][MAX_PIPE_PTS] = {};
  lv_obj_t *pipe_ln_[MAX_PIPES] = {};
  lv_obj_t *sym_box_[MAX_SYMBOLS] = {};
  lv_obj_t *val_lbl_[MAX_LABELS] = {};
  lv_obj_t *bell_box_[MAX_BELLS] = {};
};

// Rule 8: what the view keeps on the chip stays within the estimate the manifest's `memory` is held to
// (estimated_view_bytes(), tests/test_schema.cpp).
#if UINTPTR_MAX == 0xFFFFFFFFu  // a 32-bit chip, the figures' own (CHIP_POINTER_BYTES)
static_assert(sizeof(SchematicView) <= static_cast<size_t>(view_member_bytes()),
              "SchematicView outgrew view_member_bytes(): raise the estimate and the manifest's memory");
#endif

// The name of an entity slot as the tile's data has it (`entities.<slot>.name`), else `entity_id` (the tile's option:
// the data carries no options).
void entity_name(JsonObjectConst data, int slot, const char *entity_id, char *out, size_t out_sz) {
  const char *name = data["entities"][SLOT_KEYS[slot]]["name"] | "";
  if (!name[0]) name = entity_id;
  copy_str(out, out_sz, name);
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
  bool hit(int px_x, int px_y) const { return in_rect(px_x, px_y, x, y, w, h); }
};

// The confirmation before a switch (issue #6, the tile's `confirm` option): the question with the entity's name, and
// two keys. Its name comes from the tile's data, which a popup shown from a tile or its card hears (Popup::on_state).
class ConfirmPopup : public tessera::Popup {
 public:
  ConfirmPopup(const tessera::Plugin *plugin, int slot, const char *entity_id) : plugin_(plugin), slot_(slot) {
    copy_str(entity_id_, sizeof(entity_id_), entity_id);
  }

  void open(const tessera::PopupContext &c) override {
    int gap = tessera::ui::px(12);
    int key_h = tessera::ui::mm(9);
    question_ = tessera::ui::text(c.parent, tessera::Font::TITLE, theme::INK);
    int text_h = 2 * tessera::ui::line_height(tessera::Font::TITLE);
    lv_obj_set_size(question_, c.width - c.corner, text_h);
    lv_obj_set_pos(question_, 0, 0);
    set_question(entity_id_);
    int key_w = (c.width - gap) / 2;
    cancel_.make(c.parent, theme::BUTTON, theme::INK, plugin_->text("cancel"));
    yes_.make(c.parent, theme::ACCENT, theme::ON_ACCENT, plugin_->text("switch"));
    cancel_.place(0, text_h + gap, key_w, key_h);
    yes_.place(c.width - key_w, text_h + gap, key_w, key_h);
  }

  void on_state(JsonObjectConst data) override {
    char name[64];
    entity_name(data, slot_, entity_id_, name, sizeof(name));
    if (name[0]) set_question(name);
  }

  void on_tap() override {
    auto pt = tessera::tap_point();
    if (yes_.hit(pt.x, pt.y)) {
      tessera::action("homeassistant.toggle", entity_id_);
      tessera::close_popup(plugin_);
    } else if (cancel_.hit(pt.x, pt.y)) {
      tessera::close_popup(plugin_);
    }
  }

 private:
  void set_question(const char *name) {
    std::string tmpl = plugin_->text("confirm_q");
    char buf[128];
    fill_name(tmpl.c_str(), name, buf, sizeof(buf));
    tessera::ui::set_text(question_, buf);
  }

  const tessera::Plugin *plugin_;
  int slot_;
  char entity_id_[64] = {};
  lv_obj_t *question_ = nullptr;
  PopupKey cancel_;
  PopupKey yes_;
};

// The entity ids of a bell's slots, by slot (only the bell's are filled).
struct BellIds {
  char id[MAX_ENTITIES][64] = {};
};

// The alarms of a bell (issue #6): a title ("All normal", "1 alarm", "{n} alarms") and a line per alarming entity with
// its name and state, kept current from the tile's data (Popup::on_state). A tap on it closes it.
class AlarmPopup : public tessera::Popup {
 public:
  // `ids`: the entity ids of the bell's slots (the tile's options; its data carries none), copied when tapped.
  AlarmPopup(const tessera::Plugin *plugin, const BellRec &bell, const BellIds &ids)
      : plugin_(plugin), bell_(bell), ids_(ids) {}

  void open(const tessera::PopupContext &c) override {
    int lh = tessera::ui::line_height(tessera::Font::BODY);
    int gap = tessera::ui::px(6);
    title_ = tessera::ui::label(c.parent, tessera::Font::TITLE, theme::INK);
    lv_obj_set_width(title_, c.width - c.corner);
    lv_obj_set_pos(title_, 0, (c.key - tessera::ui::line_height(tessera::Font::TITLE)) / 2);
    int y = c.key + gap;
    for (int i = 0; i < MAX_BELL_ENTITIES; ++i) {
      lines_[i] = tessera::ui::label(c.parent, tessera::Font::BODY, theme::INK);
      lv_obj_set_width(lines_[i], c.width);
      lv_obj_set_pos(lines_[i], 0, y);
      show(lines_[i], false);
      y += lh + gap;
    }
    set_title(0);
  }

  void on_state(JsonObjectConst data) override {
    EntityState states[MAX_ENTITIES];
    for (int k = 0; k < bell_.count; ++k) {
      int8_t idx = bell_.entity_idxs[k];
      if (idx < 0 || idx >= MAX_ENTITIES) continue;
      copy_str(states[idx].entity_id, sizeof(states[idx].entity_id), ids_.id[idx]);
      SchematicView::read_entity(data["entities"][SLOT_KEYS[idx]], states[idx]);
    }
    int8_t slots[MAX_BELL_ENTITIES];
    int n = bell_alarm_slots(bell_, states, slots);
    set_title(n);
    for (int i = 0; i < MAX_BELL_ENTITIES; ++i) {
      if (i >= n) {
        show(lines_[i], false);
        continue;
      }
      char name[64];
      entity_name(data, slots[i], ids_.id[slots[i]], name, sizeof(name));
      const EntityState &st = states[slots[i]];
      std::string line = name;
      line += ": ";
      line += st.state[0] ? st.state : "?";
      tessera::ui::set_text(lines_[i], line);
      show(lines_[i], true);
    }
  }

  void on_tap() override { tessera::close_popup(plugin_); }

 private:
  void set_title(int n) {
    std::string tmpl = plugin_->text(alarm_title_key(n));
    char buf[64];
    fill_count(tmpl.c_str(), n, buf, sizeof(buf));
    tessera::ui::set_text(title_, buf);
  }

  const tessera::Plugin *plugin_;
  BellRec bell_;
  BellIds ids_;
  lv_obj_t *title_ = nullptr;
  lv_obj_t *lines_[MAX_BELL_ENTITIES] = {};
};

// What a tile and its card do with a tap on the drawing: switch (or ask first), or list a bell's alarms.
bool act_on_hit(const tessera::Plugin *plugin, const SchematicView &view, const TapHit &h) {
  if (h.symbol >= 0) {
    int slot = view.doc().symbols[h.symbol].entity_idx;
    // hit() gives a symbol only with a bound slot; kept here too, so this function is safe on its own.
    if (slot < 0 || slot >= MAX_ENTITIES || !view.states()[slot].entity_id[0]) return false;
    const char *eid = view.states()[slot].entity_id;
    if (view.confirm()) {
      tessera::show_popup(plugin, [plugin, slot, eid]() { return new ConfirmPopup(plugin, slot, eid); });
    } else {
      tessera::action("homeassistant.toggle", eid);
    }
    return true;
  }
  if (h.bell >= 0) {
    BellRec bell = view.doc().bells[h.bell];
    BellIds ids;
    for (int k = 0; k < bell.count; ++k) {
      int8_t idx = bell.entity_idxs[k];
      if (idx >= 0 && idx < MAX_ENTITIES) copy_str(ids.id[idx], sizeof(ids.id[idx]), view.states()[idx].entity_id);
    }
    tessera::show_popup(plugin, [plugin, bell, ids]() { return new AlarmPopup(plugin, bell, ids); },
                        tessera::PopupWidth::WIDE);
    return true;
  }
  return false;
}

class HvacTile : public tessera::Tile {
 public:
  explicit HvacTile(HvacDrawerPlugin *plugin) : plugin_(plugin) {}

  void create(const tessera::TileContext &c) override {
    tile_index_ = c.tile;
    copy_str(entity_, sizeof(entity_), c.entity);
    view_.init(c.parent, c.width, c.height, plugin_, false);
    // The options come here only (gone after create()): kept for the card, which gets none.
    plugin_->keep_options(this, c.tile, c.options);
    view_.set_options(c.options);
  }

  ~HvacTile() override { plugin_->forget_options(this); }

  void on_state(JsonObjectConst data) override { view_.update(data); }
  void on_tick(uint32_t) override { view_.tick(); }
  void on_theme() override { view_.on_theme(); }

  void on_tap() override {
    auto pt = tessera::tap_point();
    if (!act_on_hit(plugin_, view_, view_.hit(pt.x, pt.y))) {
      tessera::open_card(plugin_->plugin_id(), "detail", entity_, tile_index_);
    }
  }

 private:
  HvacDrawerPlugin *plugin_;
  int tile_index_ = -1;
  char entity_[64] = {};
  SchematicView view_;
};

// The full-screen card: the drawing, and beside or under it a list of the tile's entities with their values and, for
// the ones the schema switches, a large switch (issue #6). Its rows are made in open() for every slot; on_state lays
// them out. The card is no tile, so what it keeps is not part of the tile's `memory`.
class HvacCard : public tessera::Card {
 public:
  explicit HvacCard(HvacDrawerPlugin *plugin) : plugin_(plugin) {}

  void open(const tessera::CardContext &c) override {
    split_ = card_split(c.width, c.height, tessera::ui::mm(40));
    view_.init(c.parent, split_.map_w, split_.map_h, plugin_, true);
    {
      // The card gets no options (CardContext): the tile it was opened from kept them (keep_options).
      JsonDocument opts;
      // None kept (or unreadable): an empty schema, so the card says "paste a schema" rather than drawing nothing.
      if (!plugin_->options_of(c.tile, opts)) opts.to<JsonObject>();
      view_.set_options(opts.as<JsonObjectConst>());
    }
    row_h_ = tessera::ui::mm(10);
    int sw_w = tessera::ui::mm(14);
    int sw_h = tessera::ui::mm(8);
    int pad = tessera::ui::px(8);
    int lh = tessera::ui::line_height(tessera::Font::BODY);
    for (int i = 0; i < MAX_ENTITIES; ++i) {
      Row &r = rows_[i];
      int y = split_.list_y + i * row_h_;
      int text_w = split_.list_w - sw_w - 3 * pad;
      r.name = tessera::ui::label(c.parent, tessera::Font::BODY, theme::INK);
      lv_obj_set_width(r.name, text_w);
      lv_obj_set_pos(r.name, split_.list_x + pad, y + row_h_ / 2 - lh);
      r.value = tessera::ui::label(c.parent, tessera::Font::BODY, theme::MUTED);
      lv_obj_set_width(r.value, text_w);
      lv_obj_set_pos(r.value, split_.list_x + pad, y + row_h_ / 2);
      r.sw = tessera::ui::block(c.parent, theme::TOGGLE_OFF);
      tessera::ui::takes_taps(r.sw);
      lv_obj_set_size(r.sw, sw_w, sw_h);
      lv_obj_set_pos(r.sw, split_.list_x + split_.list_w - sw_w - pad, y + (row_h_ - sw_h) / 2);
      r.knob = tessera::ui::block(r.sw, theme::KNOB);
      int k = sw_h - 2 * tessera::ui::px(4);
      lv_obj_set_size(r.knob, k, k);
      show(r.name, false);
      show(r.value, false);
      show(r.sw, false);
    }
    shown_ = 0;
  }

  void on_state(JsonObjectConst data) override {
    view_.update(data);
    for (int i = 0; i < MAX_ENTITIES; ++i) {
      entity_name(data, i, view_.states()[i].entity_id, names_[i], sizeof(names_[i]));
    }
    paint_rows();
  }

  void on_tick(uint32_t) override { view_.tick(); }
  void on_theme() override {
    view_.on_theme();
    paint_rows();
  }

  void on_tap() override {
    auto pt = tessera::tap_point();
    if (act_on_hit(plugin_, view_, view_.hit(pt.x, pt.y))) return;
    // A tap anywhere on a row with a switch switches it: the whole row is the target, not only the switch.
    int r = card_row_at(pt.x, pt.y, split_, row_h_, shown_);
    if (r < 0 || !list_[r].toggle) return;
    int slot = list_[r].entity_idx;
    const char *eid = view_.states()[slot].entity_id;
    if (view_.confirm()) {
      const tessera::Plugin *plugin = plugin_;
      tessera::show_popup(plugin_, [plugin, slot, eid]() { return new ConfirmPopup(plugin, slot, eid); });
    } else {
      tessera::action("homeassistant.toggle", eid);
    }
  }

 private:
  struct Row {
    lv_obj_t *name = nullptr;
    lv_obj_t *value = nullptr;
    lv_obj_t *sw = nullptr;
    lv_obj_t *knob = nullptr;
  };

  void paint_rows() {
    int n = card_rows(view_.doc(), view_.states(), list_);
    int fit = rows_that_fit(split_.list_h, row_h_);
    shown_ = n < fit ? n : fit;
    for (int i = 0; i < MAX_ENTITIES; ++i) {
      Row &r = rows_[i];
      if (i >= shown_) {
        show(r.name, false);
        show(r.value, false);
        show(r.sw, false);
        continue;
      }
      const CardRow &row = list_[i];
      const EntityState &st = view_.states()[row.entity_idx];
      tessera::ui::set_text(r.name, names_[row.entity_idx]);
      char buf[64];
      if (is_unavailable_state(st)) {
        std::snprintf(buf, sizeof(buf), "?");
      } else if (row.toggle) {
        copy_str(buf, sizeof(buf), plugin_->text(entity_is_on(st) ? "on" : "off"));
      } else {
        LabelRec plain;
        format_label_text(plain, st, buf, sizeof(buf));
      }
      tessera::ui::set_text(r.value, buf);
      show(r.name, true);
      show(r.value, true);
      show(r.sw, row.toggle);
      if (row.toggle) {
        bool on = entity_is_on(st);
        // On: the GOOD tone and the knob on the right; off: the off track and the knob on the left (not colour alone).
        tessera::ui::set_fill(r.sw, on ? tessera::Tone::GOOD : tessera::Tone::NORMAL, theme::TOGGLE_OFF);
        lv_obj_align(r.knob, on ? LV_ALIGN_RIGHT_MID : LV_ALIGN_LEFT_MID, on ? -tessera::ui::px(4) : tessera::ui::px(4),
                     0);
      }
    }
  }

  HvacDrawerPlugin *plugin_;
  SchematicView view_;
  CardSplit split_;
  int row_h_ = 40;
  int shown_ = 0;
  CardRow list_[MAX_ENTITIES];
  Row rows_[MAX_ENTITIES];
  char names_[MAX_ENTITIES][48] = {};
};

}  // namespace

void HvacDrawerPlugin::keep_options(const void *owner, int tile, JsonObjectConst options) {
  forget_options(owner);
  if (tile < 0) return;
  if (measureJson(options) > MAX_OPTIONS_JSON) return;  // more than Tessera ever sends: keep nothing, the card shows empty
  std::string json;
  serializeJson(options, json);
  Kept k;
  k.owner = owner;
  k.tile = tile;
  k.json = tessera::Text(json.data(), json.size());
  kept_.push_back(std::move(k));
}

void HvacDrawerPlugin::forget_options(const void *owner) {
  for (size_t i = 0; i < kept_.size();) {
    if (kept_[i].owner == owner) kept_.erase(kept_.begin() + static_cast<long>(i));
    else ++i;
  }
}

bool HvacDrawerPlugin::options_of(int tile, JsonDocument &out) {
  if (tile < 0) return false;
  // The newest of that index: a tile made anew for the same place may come before the old one is deleted.
  for (size_t i = kept_.size(); i-- > 0;) {
    if (kept_[i].tile != tile) continue;
    if (!deserializeJson(out, kept_[i].json.data(), kept_[i].json.size())) return true;
    kept_.erase(kept_.begin() + static_cast<long>(i));  // unreadable: dropped, not read again
    return false;
  }
  return false;
}

void HvacDrawerPlugin::setup() {
  add_tile("schematic", [this]() { return new HvacTile(this); });
  add_card("detail", [this]() { return new HvacCard(this); }, true);
}

}  // namespace hvac_drawer
