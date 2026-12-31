// The picture tile and its full-screen card (docs/DISPLAY.md): a finished picture from Home Assistant's `hvac_drawer`
// integration, and over it the live elements the integration computed. Everything that can be computed without LVGL
// is in hvac_display.h.
#include "hvac_display.h"

#include <cinttypes>
#include <cstdio>
#include <string>

#include "esphome/core/hal.h"
#include "hvac_drawer.h"
#include "hvac_ui.h"

namespace hvac_drawer {

namespace {

namespace ui = tessera::ui;
using namespace display;
using tessera::Font;
using tessera::PictureState;
using tessera::Tone;

constexpr const char *TAP_ACTION = "hvac_drawer.tap";
constexpr uint32_t ANSWER_MS = 10000;  // Home Assistant's answer to a tap, and the integration's own half second
constexpr uint32_t NOTE_MS = 8000;     // how long the line about a tap stays

// The text sizes of the contract: 0 small, 1 medium, 2 large.
constexpr Font SIZES[3] = {Font::BODY, Font::BODY_LARGE, Font::HEADLINE};

Tone tone_of(Hue hue) {
  switch (hue) {
    case Hue::ACCENT: return Tone::ACCENT;
    case Hue::BUSY:   return Tone::BUSY;
    case Hue::ALERT:  return Tone::ALERT;
    case Hue::GOOD:   return Tone::GOOD;
    default:          return Tone::NORMAL;
  }
}

// Asks the integration to switch what lies under tap area `index`. It answers for the published areas only, and not at
// all when `rev` is not its own any more.
bool send_tap(const char *entity, const char *rev, int index) {
  JsonDocument fields;
  fields["rev"] = rev;
  fields["index"] = index;
  return tessera::action(TAP_ACTION, entity, fields);
}

bool send_select(const char *entity, const char *rev, int index, const char *option) {
  JsonDocument fields;
  fields["rev"] = rev;
  fields["index"] = index;
  fields["option"] = option;
  return tessera::action("hvac_drawer.select", entity, fields);
}

bool send_number(const char *entity, const char *rev, int index, double value) {
  JsonDocument fields;
  fields["rev"] = rev;
  fields["index"] = index;
  fields["value"] = value;
  return tessera::action("hvac_drawer.set_number", entity, fields);
}

lv_area_t area_of(int x, int y, int w, int h) {
  lv_area_t a;
  a.x1 = x;
  a.y1 = y;
  a.x2 = x + w - 1;
  a.y2 = y + h - 1;
  return a;
}

// Draws into one redrawn area, in the glass's pixels, and leaves out what lies beside it.
struct Pen {
  lv_layer_t *layer;
  lv_area_t clip;

  bool sees(const lv_area_t &a) const {
    return a.x1 <= clip.x2 && a.x2 >= clip.x1 && a.y1 <= clip.y2 && a.y2 >= clip.y1;
  }
  void fill(const lv_area_t &a, lv_color_t color, int radius = 0) const {
    if (a.x2 < a.x1 || a.y2 < a.y1 || !sees(a)) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = color;
    d.bg_opa = LV_OPA_COVER;
    d.radius = radius;
    lv_draw_rect(layer, &d, &a);
  }
  void outline(const lv_area_t &a, lv_color_t color, int width, int radius) const {
    if (a.x2 < a.x1 || a.y2 < a.y1 || !sees(a)) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = LV_OPA_TRANSP;
    d.border_color = color;
    d.border_opa = LV_OPA_COVER;
    d.border_width = width;
    d.radius = radius;
    lv_draw_rect(layer, &d, &a);
  }
  void triangle(int x1, int y1, int x2, int y2, int x3, int y3, lv_color_t color) const {
    lv_draw_triangle_dsc_t d;
    lv_draw_triangle_dsc_init(&d);
    d.p[0].x = x1;
    d.p[0].y = y1;
    d.p[1].x = x2;
    d.p[1].y = y2;
    d.p[2].x = x3;
    d.p[2].y = y3;
    d.color = color;
    d.opa = LV_OPA_COVER;
    lv_draw_triangle(layer, &d);
  }
  void line(int x1, int y1, int x2, int y2, int width, lv_color_t color) const {
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.color = color;
    d.opa = LV_OPA_COVER;
    d.width = width;
    d.round_start = d.round_end = 1;
    d.p1.x = x1;
    d.p1.y = y1;
    d.p2.x = x2;
    d.p2.y = y2;
    lv_draw_line(layer, &d);
  }
  void arc(int x, int y, int radius, int from, int to, int width, lv_color_t color) const {
    lv_draw_arc_dsc_t d;
    lv_draw_arc_dsc_init(&d);
    d.color = color;
    d.opa = LV_OPA_COVER;
    d.width = width;
    d.center.x = x;
    d.center.y = y;
    d.radius = static_cast<uint16_t>(radius < 1 ? 1 : radius);
    d.start_angle = from;
    d.end_angle = to;
    lv_draw_arc(layer, &d);
  }
  // One line from (x, y). `text` outlives the drawing: a constant, or a member that changes only between two drawings.
  void text(int x, int y, int width, const char *text, Font size, lv_color_t color,
            lv_text_align_t align = LV_TEXT_ALIGN_LEFT) const {
    const lv_font_t *font = ui::font(size);
    if (!font || !text || !text[0]) return;
    const lv_area_t a = area_of(x, y, width, lv_font_get_line_height(font));
    if (!sees(a)) return;
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.font = font;
    d.color = color;
    d.text = text;
    d.align = align;
    d.flag = LV_TEXT_FLAG_EXPAND;  // never a second line
    lv_draw_label(layer, &d, &a);
  }
};

void draw_sign(const Pen &pen, const Mark &mark, int x, int y, int r, lv_color_t color) {
  const int stroke = r / 6 < 1 ? 1 : r / 6;
  auto px = [x, r](int v) { return x + unit_px(v, r); };
  auto py = [y, r](int v) { return y + unit_px(v, r); };
  for (int i = 0; i < mark.count; ++i) {
    const Prim &p = mark.prims[i];
    switch (p.op) {
      case Op::TRI: pen.triangle(px(p.a), py(p.b), px(p.c), py(p.d), px(p.e), py(p.f), color); break;
      case Op::RECT: {
        lv_area_t a;
        a.x1 = px(p.a);
        a.y1 = py(p.b);
        a.x2 = px(p.c);
        a.y2 = py(p.d);
        pen.fill(a, color);
        break;
      }
      case Op::LINE: pen.line(px(p.a), py(p.b), px(p.c), py(p.d), stroke, color); break;
      case Op::DISC: {
        const int disc = unit_px(p.c, r) < 1 ? 1 : unit_px(p.c, r);
        pen.fill(area_of(px(p.a) - disc, py(p.b) - disc, 2 * disc + 1, 2 * disc + 1), color, LV_RADIUS_CIRCLE);
        break;
      }
      case Op::ARC: pen.arc(px(p.a), py(p.b), unit_px(p.c, r), p.d * 3, p.e * 3, stroke, color); break;
    }
  }
  if (mark.text) {
    const int line = ui::line_height(Font::BODY);
    pen.text(x - r, y - line / 2, 2 * r + 1, mark.text, Font::BODY, color, LV_TEXT_ALIGN_CENTER);
  }
}

// The small mark beside a value, on the plate the card draws under it (the colour of a key), so without an edge.
void draw_mini(const Pen &pen, const Mark &mark, int x, int y, int r) {
  const lv_area_t a = area_of(x - r, y - r, 2 * r + 1, 2 * r + 1);
  const lv_color_t fill = ui::tone_color(tone_of(mark.hue), theme::OFF);
  if (mark.badge == Badge::TRIANGLE) {
    pen.triangle(x, y - r, x - r, y + r, x + r, y + r, fill);
    draw_sign(pen, MINI_WARNING, x, y, r, ui::color(theme::PRESET_INK_DARK));
    return;
  }
  const int radius = mark.badge == Badge::CIRCLE ? LV_RADIUS_CIRCLE : r / 4;
  const bool hollow = mark.hue == Hue::HOLLOW;
  if (hollow) pen.outline(a, ui::color(theme::MUTED), 1, radius);
  else pen.fill(a, fill, radius);
  draw_sign(pen, mark, x, y, r, ui::color(hollow ? theme::INK : theme::ON_ACCENT));
}

// A badge of radius `r` around (x, y), with an edge of the card's colour so it stands off the picture.
void draw_mark(const Pen &pen, const Mark &mark, int x, int y, int r) {
  const lv_area_t whole_area = area_of(x - r, y - r, 2 * r + 1, 2 * r + 1);
  if (!pen.sees(whole_area)) return;
  const bool hollow = mark.hue == Hue::HOLLOW;
  const int edge = r / 8 < 1 ? 1 : r / 8;
  const lv_color_t ground = ui::color(theme::CARD);
  const lv_color_t fill = hollow ? ground : ui::tone_color(tone_of(mark.hue), theme::OFF);
  const lv_area_t inner = area_of(x - r + edge, y - r + edge, 2 * (r - edge) + 1, 2 * (r - edge) + 1);
  if (mark.badge == Badge::TRIANGLE) {
    pen.triangle(x, y - r, x - r, y + r - 1, x + r, y + r - 1, ground);
    pen.triangle(x, y - r + 2 * edge, x - r + 2 * edge, y + r - 1 - edge, x + r - 2 * edge, y + r - 1 - edge, fill);
  } else {
    const int radius = mark.badge == Badge::CIRCLE ? LV_RADIUS_CIRCLE : r / 4;
    pen.fill(whole_area, ground, radius);
    pen.fill(inner, fill, radius);
    if (hollow) pen.outline(inner, ui::color(theme::MUTED), edge, radius);
  }
  draw_sign(pen, mark, x, y, r, ui::color(hollow ? theme::INK : theme::ON_ACCENT));
}

// ---- The drawing, the same in the tile and in its card ----

class PictureView : private HvacDrawerPlugin::Asker {
 public:
  ~PictureView() {
    if (plugin_) plugin_->forget_question(this);
  }
  // `note_size`: tell when the picture was not made for this size (the tile; a card is always another size).
  void create(lv_obj_t *parent, int width, int height, HvacDrawerPlugin *plugin, const char *entity, bool note_size) {
    plugin_ = plugin;
    width_ = width;
    height_ = height;
    note_size_ = note_size;
    copy_str(entity_, sizeof(entity_), entity);
    seen_tap_ = plugin_->sent_tap().number;
    metrics_.mark = ui::px(14);
    metrics_.mini = ui::px(8);
    metrics_.arrow = ui::px(9);
    metrics_.bar = ui::px(8);
    metrics_.pad = ui::px(4);
    metrics_.badge = ui::px(10);
    for (int i = 0; i < 3; ++i) metrics_.line[i] = ui::line_height(SIZES[i]);

    if (entity_[0] && ui::pictures()) {
      place_ = ui::picture(parent, tessera::Placeholder::NONE);
      lv_obj_set_size(place_, width_, height_);
      lv_obj_set_pos(place_, 0, 0);
      lv_obj_set_style_radius(place_, 0, 0);
    }
    layer_ = lv_obj_create(parent);
    lv_obj_remove_style_all(layer_);
    lv_obj_set_size(layer_, width_, height_);
    lv_obj_set_pos(layer_, 0, 0);
    lv_obj_remove_flag(layer_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(layer_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(layer_, &PictureView::draw_cb, LV_EVENT_DRAW_MAIN_END, this);

    // A line along the bottom: a tap's answer, a picture that did not come, another size.
    strip_ = ui::block(parent, theme::KEY);
    lv_obj_set_style_radius(strip_, ui::px(6), 0);
    strip_text_ = ui::label(strip_, Font::BODY, theme::INK);
    lv_obj_set_pos(strip_text_, ui::px(8), ui::px(4));
    show(strip_, false);

    // Instead of a drawing: what is missing, and before an entity is chosen the size to make the picture in.
    size_text_ = ui::label(parent, Font::VALUE, theme::INK);
    lv_obj_set_width(size_text_, width_);
    lv_obj_set_style_text_align(size_text_, LV_TEXT_ALIGN_CENTER, 0);
    message_ = ui::text(parent, Font::BODY_LARGE, theme::INK);
    lv_obj_set_style_text_align(message_, LV_TEXT_ALIGN_CENTER, 0);
    blank_ = entity_[0] || !note_size_ ? Issue::WAITING : Issue::NO_ENTITY;  // a card's size is no size to send
    doc_.issue = blank_;
    show_issue();
  }

  void update(JsonObjectConst data) {
    // What comes is read beside what shows, so only the difference is drawn. Both are in PSRAM and gone after the call.
    tessera::List<Doc> fresh(1);
    read(data, fresh[0]);
    const Doc &next = fresh[0];
    const bool was_drawn = doc_.issue == Issue::NONE, drawn = next.issue == Issue::NONE;
    const bool other = !was_drawn || !drawn || std::strcmp(doc_.rev, next.rev) != 0 ||
                       std::strcmp(doc_.alt, next.alt) != 0 || !same_layout(doc_, next);
    if (!drawn) {
      const bool changed = doc_.issue != next.issue;
      doc_ = next;
      pending_ = asking_ = -1;
      if (changed) {
        // No old picture and no old value stays behind a message.
        if (place_) ui::set_picture(place_, "");
        picture_ = Picture::NONE;
        shown_pic_[0] = '\0';
        show_issue();
      }
      return;
    }
    if (other) {
      const bool new_rev = !was_drawn || std::strcmp(doc_.rev, next.rev) != 0;
      // A frame stays on no tap area of another layout, also when a wrong `rev` did not say it changed.
      if (new_rev || !same_layout(doc_, next)) pending_ = asking_ = -1;
      doc_ = next;
      if (new_rev) {
        // The elements belong to the new picture: the old one goes at once.
        if (place_) ui::set_picture(place_, "");
        picture_ = Picture::NONE;
        shown_pic_[0] = '\0';
      }
      show_issue();
      ask_picture();
      for (int i = 0; i < doc_.slot_count; ++i) fit(i);
      lv_obj_invalidate(layer_);
      place_layer();
      show_lag();
      write_strip();
      return;
    }
    if (std::strcmp(doc_.pic, next.pic) != 0) {
      // The same drawing with other state colours: the old picture stays until the new one is here.
      std::memcpy(doc_.pic, next.pic, sizeof(doc_.pic));
      ask_picture(picture_ == Picture::SHOWN);
      show_lag();
    }
    change_to(next);
  }

  void tick() {
    take_sent_tap();
    const uint32_t now = esphome::millis();
    if (pending_ >= 0 && now - pending_ms_ >= ANSWER_MS) {
      const bool value = pending_ < doc_.tap_count && (doc_.taps[pending_].is_number || doc_.taps[pending_].is_select);
      const bool missed = misses_answer(doc_, pending_, pending_value_);
      mark_tap(-1);
      if (missed) note(value ? "tap_no_new_value" : "tap_no_answer");
    }
    if (note_key_ && now - note_ms_ >= NOTE_MS) note_key_ = nullptr;
    if (picture_ == Picture::WAITING && none_seen_ && now - asked_ms_ >= PICTURE_GRACE_MS) picture_ = Picture::MISSING;
    place_layer();
    show_lag();
    write_strip();
  }

  void on_theme() {
    ui::set_color(size_text_, theme::INK);
    ui::set_color(message_, theme::INK);
    ui::set_color(strip_text_, theme::INK);
    ui::set_fill(strip_, Tone::NORMAL, theme::KEY);
    lv_obj_invalidate(layer_);
    ask_picture();
    write_strip();
  }

  void on_picture(lv_obj_t *place, PictureState state) {
    if (!place_ || place != place_ || doc_.issue != Issue::NONE) return;
    // Tessera tells NONE and FAILED only for a place with no picture on it (checked in its plugin host): while the old
    // picture stays after a change of `p` alone, a late "no picture" never comes here. So when one comes the place is
    // empty, and forgetting `shown_pic_` below is right. If a later Tessera told it with the old picture still on, the
    // view would say "loading" and then "no picture" over that picture: watch for it in docs/KIJELZOS-PROBA.md 6.3.
    if (state == PictureState::NONE && esphome::millis() - asked_ms_ < PICTURE_GRACE_MS) {
      // Not yet said: tick() does when no picture comes in time. The one shown before is gone already (see above).
      none_seen_ = true;
      picture_ = Picture::WAITING;
    } else {
      picture_ = state == PictureState::SHOWN ? Picture::SHOWN : state == PictureState::NONE ? Picture::MISSING : Picture::FAILED;
    }
    // The app tells of the place's last address only: what shows now is the picture of the version asked for last.
    if (picture_ == Picture::SHOWN) std::memcpy(shown_pic_, asked_pic_, sizeof(shown_pic_));
    else shown_pic_[0] = '\0';
    place_layer();
    show_lag();
    write_strip();
  }

  // A tap at (x, y). True when it lay on a tap area, whatever came of it.
  bool tap(int x, int y);

  bool drawn() const { return doc_.issue == Issue::NONE; }

 private:
  enum class Picture : uint8_t { NONE, WAITING, SHOWN, MISSING, FAILED };

  // The API does not say which look is on: in the dark one a card is dark.
  static bool dark() { return lv_color_brightness(ui::color(theme::CARD)) < 128; }

  // ---- Reading ----

  // The pieces of a list attribute; a piece that is no text stays null. -1 for no list.
  static int pieces(JsonVariantConst list, const char **out) {
    if (!list.is<JsonArrayConst>()) return -1;
    int n = 0;
    for (JsonVariantConst item : list.as<JsonArrayConst>()) {
      if (n > MAX_PIECES) break;  // one over the limit is enough to be refused
      if (n < MAX_PIECES) out[n] = item.is<const char *>() ? item.as<const char *>() : nullptr;
      ++n;
    }
    return n;
  }

  void read(JsonObjectConst data, Doc &out) const {
    JsonObjectConst a = data["attributes"];
    const char *d[MAX_PIECES] = {}, *v[MAX_PIECES] = {}, *s[MAX_PIECES] = {};
    const char *tr[MAX_PIECES] = {}, *tn[MAX_PIECES] = {}, *an[MAX_PIECES] = {}, *al[MAX_PIECES] = {};
    Input in;
    in.chosen = entity_[0] != '\0';
    in.wait = data["wait"] | static_cast<const char *>(nullptr);
    in.state = data["state"] | static_cast<const char *>(nullptr);
    in.has_fmt = !a["fmt"].isNull();
    in.fmt = a["fmt"] | -1;
    in.rev = a["rev"] | static_cast<const char *>(nullptr);
    in.p = a["p"] | static_cast<const char *>(nullptr);
    in.alt = a["alt"] | static_cast<const char *>(nullptr);
    in.has_n = a["n"].is<int>();
    in.n = a["n"] | -1;
    in.d = d;
    in.v = v;
    in.s = s;
    in.t = tr;
    in.tn = tn;
    in.an = an;
    in.a = al;
    in.d_count = pieces(a["d"], d);
    in.v_count = pieces(a["v"], v);
    in.s_count = pieces(a["s"], s);
    in.t_count = a["t"].isNull() ? 0 : pieces(a["t"], tr);
    in.tn_count = a["tn"].isNull() ? 0 : pieces(a["tn"], tn);
    in.an_count = a["an"].isNull() ? 0 : pieces(a["an"], an);
    in.a_count = a["a"].isNull() ? 0 : pieces(a["a"], al);
    tessera::List<char> scratch(V_BYTES, '\0');
    load(in, scratch.data(), scratch.size(), out);
    if (out.issue == Issue::NO_ENTITY) out.issue = blank_;
  }

  // ---- Changes ----

  Rect rect(int i) const { return slot_rect(map_, doc_.slots[i], fits_[i], metrics_, width_, height_); }

  void touch(const Rect &r) {
    if (r.empty()) return;
    lv_area_t at;
    lv_obj_get_coords(layer_, &at);
    const lv_area_t a = area_of(at.x1 + r.x, at.y1 + r.y, r.w, r.h);
    lv_obj_invalidate_area(layer_, &a);
  }

  void fit(int i) {
    const Slot &s = doc_.slots[i];
    TextFit f;
    if (s.kind == 'V') {
      f = fit_text(s, map_len(map_, s.w), metrics_,
                   [](const char *text, int font) { return ui::text_width(text, SIZES[font]); });
      if (trend_marked(s)) {
        const int w = ARROW_GAP + ui::text_width(trend_arrow(s, f.font), SIZES[f.font]);
        f.arrow = static_cast<uint8_t>(w > 255 ? 255 : w);
      }
    } else if (s.kind == 'A' && whole(s.text, BELL_COUNT_MOST) > 0) {
      f.width = static_cast<int16_t>(ui::text_width(s.text, SIZES[0]));
    }
    fits_[i] = f;
  }

  // The same drawing with other values: only what differs is drawn again.
  void change_to(const Doc &next) {
    const Change change =
        take_values(doc_, next, MOST_AREAS, pending_, [this](int i) { touch(rect(i)); }, [this](int i) { fit(i); });
    if (change.all) lv_obj_invalidate(layer_);
    if (change.answered && pending_ >= 0) {
      mark_tap(-1);
      note_key_ = nullptr;
      write_strip();
    }
  }

  // `quiet`: a picture of this drawing shows already, so nothing is said while the next one comes.
  void ask_picture(bool quiet = false) {
    if (doc_.issue != Issue::NONE || !place_) return;
    char url[ENTITY_BYTES + 40];
    if (!picture_url(doc_, entity_, dark(), url, sizeof(url))) return;
    if (url_.size() && !std::strcmp(url_.c_str(), url) && picture_ != Picture::NONE) return;
    url_ = url;
    asked_ms_ = esphome::millis();
    none_seen_ = false;
    // The picture on the glass falls behind with the first version after its own; a later one does not start it again.
    if (shown_pic_[0] && !std::strcmp(shown_pic_, asked_pic_) && std::strcmp(shown_pic_, doc_.pic) != 0) behind_ms_ = asked_ms_;
    std::memcpy(asked_pic_, doc_.pic, sizeof(asked_pic_));
    if (!quiet) picture_ = Picture::WAITING;
    ui::set_picture(place_, url, tessera::Fit::CONTAIN);
  }

  // Puts the elements where the picture's pixels are, when that has changed.
  void place_layer() {
    if (doc_.issue != Issue::NONE) return;
    Rect frame{0, 0, width_, height_};
    // A screen with less memory gets a smaller picture, in the middle of its place.
    lv_obj_t *image = place_ ? lv_obj_get_child(place_, 0) : nullptr;
    if (image && !lv_obj_has_flag(image, LV_OBJ_FLAG_HIDDEN)) {
      lv_obj_update_layout(place_);
      lv_area_t in, out;
      lv_obj_get_coords(place_, &out);
      lv_obj_get_coords(image, &in);
      const Rect shown{int(in.x1 - out.x1), int(in.y1 - out.y1), int(lv_area_get_width(&in)), int(lv_area_get_height(&in))};
      if (shown.w > 1 && shown.h > 1) frame = shown;
    }
    const Mapping m = contain(frame, doc_.width, doc_.height);
    if (same(m, map_)) return;
    map_ = m;
    for (int i = 0; i < doc_.slot_count; ++i) fit(i);
    lv_obj_invalidate(layer_);
  }

  // ---- Words ----

  void show_issue() {
    const bool message = doc_.issue != Issue::NONE;
    show(layer_, !message);
    show(message_, message);
    const bool with_size = doc_.issue == Issue::NO_ENTITY;
    show(size_text_, with_size);
    if (!message) return;
    show(strip_, false);
    note_key_ = nullptr;
    std::string words;
    if (with_size && (width_ < MIN_SIDE || height_ < MIN_SIDE || width_ > MAX_SIDE || height_ > MAX_SIDE)) {
      words = plugin_->text("pic_bad_size");
    } else {
      words = plugin_->text(issue_key(doc_.issue));
    }
    const char *code = issue_code(doc_.issue);
    if (code[0]) words = words + " (" + code + ")";
    ui::set_text(message_, words);

    const int inset = ui::px(12), room = width_ - 2 * inset;
    const int line = ui::line_height(Font::BODY_LARGE), size_h = with_size ? ui::line_height(Font::VALUE) + ui::px(8) : 0;
    // As many lines as the words need, and the tile has.
    int lines = ui::text_width(words, Font::BODY_LARGE) * 5 / 4 / (room < 1 ? 1 : room) + 1;
    while (lines > 1 && lines * line + size_h > height_) --lines;
    const int top = (height_ - size_h - lines * line) / 2;
    lv_obj_set_size(message_, room, lines * line);
    lv_obj_set_pos(message_, inset, (top < 0 ? 0 : top) + size_h);
    if (!with_size) return;
    char size[24];
    snprintf(size, sizeof(size), ui::covers("×", Font::VALUE) ? "%d × %d" : "%d x %d", width_, height_);
    ui::set_text(size_text_, size);
    lv_obj_set_pos(size_text_, 0, top < 0 ? 0 : top);
  }

  // The badge in the corner when the picture is not current; it changes only after the grace period, so a picture that
  // comes in time never makes it flash up.
  void show_lag() {
    Freshness f;
    f.drawn = doc_.issue == Issue::NONE;
    f.place = place_ != nullptr;
    f.missing = picture_ == Picture::MISSING || picture_ == Picture::FAILED;
    f.behind = shown_pic_[0] && std::strcmp(shown_pic_, doc_.pic) != 0;
    f.behind_ms = f.behind ? esphome::millis() - behind_ms_ : 0;
    const Lag lag = lag_of(f);
    if (lag == lag_) return;
    lag_ = lag;
    touch(lag_rect(width_, metrics_.badge, ui::px(4)));
  }

  void note(const char *key) {
    note_key_ = key;
    note_ms_ = esphome::millis();
  }

  // The most important thing there is to say, or nothing.
  void write_strip() {
    if (doc_.issue != Issue::NONE) return;
    std::string words;
    if (note_key_) words = plugin_->text(note_key_);
    else if (pending_ >= 0) words = plugin_->text("tap_sent");
    else if (!ui::pictures()) words = plugin_->text("pic_unsupported");
    else if (picture_ == Picture::WAITING) words = plugin_->text("pic_loading");
    else if (picture_ == Picture::MISSING || picture_ == Picture::FAILED) words = plugin_->text("pic_failed");
    else if (lag_ == Lag::OLD_PICTURE) words = plugin_->text("pic_old");
    else if (note_size_ && (doc_.width != width_ || doc_.height != height_)) {
      char sizes[64];
      snprintf(sizes, sizeof(sizes), ui::covers("×", Font::BODY) ? ": %d×%d -> %d×%d" : ": %dx%d -> %dx%d", doc_.width,
               doc_.height, width_, height_);
      words = plugin_->text("pic_other_size") + std::string(sizes);
    }
    show(strip_, !words.empty());
    if (words.empty()) return;
    ui::set_text(strip_text_, words);
    const int line = ui::line_height(Font::BODY), inset = ui::px(8);
    int w = ui::text_width(words, Font::BODY) + 2;
    if (w > width_ - 2 * inset) w = width_ - 2 * inset;
    lv_obj_set_size(strip_text_, w, line);
    lv_obj_set_size(strip_, w + 2 * inset, line + 2 * ui::px(4));
    lv_obj_set_pos(strip_, 0, height_ - line - 2 * ui::px(4));
  }

  // ---- Taps ----

  int finger() const { return ui::mm(7); }

  // The area with a frame: the one the question is about, else the one that waits for its answer.
  int framed() const { return asking_ >= 0 ? asking_ : pending_; }
  void mark_tap(int index) {
    if (index == pending_) return;
    touch_tap(framed());
    pending_ = index;
    pending_ms_ = esphome::millis();
    touch_tap(framed());
  }
  void mark_question(int index) {
    if (index == asking_) return;
    touch_tap(framed());
    asking_ = index;
    touch_tap(framed());
  }
  // The popup is gone: by its keys, its close key, a tap beside it, or anything else that takes a popup away.
  void question_over() override {
    mark_question(-1);
    take_sent_tap();
  }
  void touch_tap(int index) {
    if (index >= 0 && index < doc_.tap_count) touch(tap_rect(map_, doc_.taps[index], finger()));
  }
  void sent(int index, bool went, double value = NAN) {
    note_key_ = nullptr;
    pending_value_ = value;
    if (went) {
      mark_tap(-1);
      mark_tap(index);
    } else {
      note("tap_not_sent");
    }
    write_strip();
  }
  // What a popup sent for this entity.
  void take_sent_tap() {
    const auto &last = plugin_->sent_tap();
    if (last.number == seen_tap_) return;
    seen_tap_ = last.number;
    if (same_drawing(doc_, entity_, last.entity.c_str(), last.rev.c_str())) sent(last.index, last.sent, last.value);
  }

  // ---- Drawing ----

  static void draw_cb(lv_event_t *e) {
    auto *self = static_cast<PictureView *>(lv_event_get_user_data(e));
    lv_layer_t *layer = lv_event_get_layer(e);
    if (!self || !layer || self->doc_.issue != Issue::NONE) return;
    lv_area_t at;
    lv_obj_get_coords(self->layer_, &at);
    self->draw(Pen{layer, layer->_clip_area}, at.x1, at.y1);
  }

  void draw(const Pen &pen, int ox, int oy) const {
    for (int i = 0; i < doc_.slot_count; ++i) {
      const Rect r = rect(i);
      if (r.empty()) continue;
      const lv_area_t a = area_of(ox + r.x, oy + r.y, r.w, r.h);
      if (!pen.sees(a)) continue;
      const Slot &s = doc_.slots[i];
      switch (s.kind) {
        case 'V': draw_value(pen, s, fits_[i], a); break;
        case 'M': {
          const bool keep = !doc_.tinted || s.state == 'm' || s.state == 'f' || s.state == 'w' || s.state == 'u';
          if (keep) draw_mark(pen, *mark_for(s.state), ox + map_px(map_, s.x), oy + map_py(map_, s.y), metrics_.mark);
          break;
        }
        case 'P': draw_bar(pen, s, a); break;
        case 'F': draw_arrow(pen, s, a); break;
        case 'A': draw_bell(pen, s, a); break;
        default: break;
      }
    }
    const int tap = framed();
    if (tap >= 0 && tap < doc_.tap_count) {
      const Rect r = tap_rect(map_, doc_.taps[tap], finger());
      pen.outline(area_of(ox + r.x, oy + r.y, r.w, r.h), ui::color(theme::ACCENT), ui::px(3), ui::px(6));
    }
    if (const Mark *badge = lag_mark(lag_)) {
      const Rect r = lag_rect(width_, metrics_.badge, ui::px(4));
      draw_mark(pen, *badge, ox + r.x + metrics_.badge, oy + r.y + metrics_.badge, metrics_.badge);
    }
  }

  static constexpr int ARROW_GAP = 2;  // between a value's text and its trend arrow
  static const char *trend_arrow(const Slot &s, int font) {
    if (s.trend == '+') return ui::covers("↑", SIZES[font]) ? "↑" : "^";
    return ui::covers("↓", SIZES[font]) ? "↓" : "v";
  }

  void draw_value(const Pen &pen, const Slot &s, const TextFit &f, const lv_area_t &a) const {
    const Mark *mark = mark_for(s.state);
    if (value_framed(s)) {
      pen.fill(a, ui::color(theme::KEY), ui::px(4));  // the plate's own colour, also where a long text leaves the plate
      pen.outline(a, ui::tone_color(Tone::ALERT, theme::INK), 2, ui::px(4));
    }
    if (mark) {
      draw_mini(pen, *mark, a.x1 + metrics_.pad + metrics_.mini, (a.y1 + a.y2) / 2, metrics_.mini);
    }
    pen.text(a.x1 + metrics_.pad + lead(s, metrics_), a.y1 + 1, f.width + 2, s.text, SIZES[f.font],
             ui::color(s.state == 'u' ? theme::MUTED : theme::INK));
    if (trend_marked(s)) {
      pen.text(a.x1 + metrics_.pad + lead(s, metrics_) + f.width + ARROW_GAP, a.y1 + 1, f.arrow, trend_arrow(s, f.font),
               SIZES[f.font], ui::color(s.trend == '+' ? theme::ACCENT : theme::MUTED));
    }
  }

  void draw_bar(const Pen &pen, const Slot &s, const lv_area_t &a) const {
    const int w = lv_area_get_width(&a), h = lv_area_get_height(&a);
    pen.fill(a, ui::color(theme::CARD));
    pen.outline(a, ui::color(theme::INK), 1, 0);
    const int room = w - 4, fill = bar_fill(s, room);
    if (fill >= 0) {
      pen.fill(area_of(a.x1 + 2, a.y1 + 2, fill, h - 4), ui::color(theme::ACCENT));
      return;
    }
    // Not known: a dashed middle, unlike both the empty and the full bar.
    for (int x = 2; x + h / 2 <= room; x += h) pen.fill(area_of(a.x1 + 2 + x, a.y1 + h / 2 - 1, h / 2, 2), ui::color(theme::MUTED));
  }

  // White with a dark edge, so it shows on a pipe of any colour in both looks.
  void draw_arrow(const Pen &pen, const Slot &s, const lv_area_t &a) const {
    const int x = (a.x1 + a.x2) / 2, y = (a.y1 + a.y2) / 2;
    const int dx = s.opt == 'e' ? 1 : s.opt == 'w' ? -1 : 0, dy = s.opt == 's' ? 1 : s.opt == 'n' ? -1 : 0;
    auto head = [&](int n, lv_color_t color) {
      pen.triangle(x + dx * n, y + dy * n, x - dx * n - dy * n, y - dy * n - dx * n, x - dx * n + dy * n,
                   y - dy * n + dx * n, color);
    };
    head(metrics_.arrow, ui::color(theme::PRESET_INK_DARK));
    head(metrics_.arrow * 2 / 3, ui::color(theme::ON_ACCENT));
  }

  void draw_bell(const Pen &pen, const Slot &s, const lv_area_t &a) const {
    const int count = whole(s.text, BELL_COUNT_MOST), r = metrics_.mark;
    if (count <= 0) {
      // Quiet, without a number; "?" when the count is not there.
      draw_mark(pen, s.state == 'u' || count < 0 ? *mark_for('u') : BELL_QUIET, a.x1 + r, a.y1 + r, r);
      return;
    }
    const int edge = r / 8 < 1 ? 1 : r / 8;
    pen.fill(a, ui::color(theme::CARD), r / 4);
    pen.fill(area_of(a.x1 + edge, a.y1 + edge, lv_area_get_width(&a) - 2 * edge, lv_area_get_height(&a) - 2 * edge),
             ui::tone_color(Tone::ALERT, theme::INK), r / 4);
    draw_sign(pen, BELL_RINGS, a.x1 + r, a.y1 + r, r, ui::color(theme::ON_ACCENT));
    pen.text(a.x1 + 2 * r + metrics_.pad, a.y1 + r - metrics_.line[0] / 2, a.x2 - a.x1 - 2 * r, s.text, SIZES[0],
             ui::color(theme::ON_ACCENT));
  }

  HvacDrawerPlugin *plugin_ = nullptr;
  lv_obj_t *place_ = nullptr, *layer_ = nullptr, *strip_ = nullptr, *strip_text_ = nullptr, *size_text_ = nullptr,
           *message_ = nullptr;
  int width_ = 0, height_ = 0;
  char entity_[ENTITY_BYTES] = {};
  tessera::Text url_;
  Metrics metrics_;
  Mapping map_;
  const char *note_key_ = nullptr;
  uint32_t note_ms_ = 0, pending_ms_ = 0, seen_tap_ = 0, asked_ms_ = 0;
  uint32_t behind_ms_ = 0;  // when the picture on the glass fell behind the data's version
  char asked_pic_[9] = {};  // the version of the address asked for last
  char shown_pic_[9] = {};  // the version of the picture on the glass, "" for none
  Lag lag_ = Lag::NONE;     // what the badge in the corner says
  int asking_ = -1;   // the tap area the popup asks about
  int pending_ = -1;  // the tap area that was sent and has no answer yet
  double pending_value_ = NAN;  // the number it was set to
  Picture picture_ = Picture::NONE;
  bool note_size_ = false;
  bool none_seen_ = false;  // the app said "no picture" for this address while it was still new
  Issue blank_ = Issue::WAITING;  // what shows without an entity
  Doc doc_;
  TextFit fits_[MAX_SLOTS];
};

// What a view keeps on the chip stays within the estimate `memory` of the manifest is held to (tests/test_display.cpp).
#if UINTPTR_MAX == 0xFFFFFFFFu
static_assert(sizeof(PictureView) <= static_cast<size_t>(member_bytes()), "raise display::member_bytes() and the manifest's memory");
#endif

// Closes a popup of a tap area when its drawing is gone (Popup::on_state).
void close_when_gone(HvacDrawerPlugin *plugin, JsonObjectConst data, const char *rev) {
  if (drawing_gone(data["wait"] | "", data["state"] | "", data["attributes"]["rev"] | "", rev)) tessera::close_popup(plugin);
}

class TapPopup : public tessera::Popup {
 public:
  TapPopup(HvacDrawerPlugin *plugin, const char *entity, const char *rev, int index, uint32_t question,
           const char *name = "")
      : plugin_(plugin), index_(index), number_(question) {
    copy_str(entity_, sizeof(entity_), entity);
    copy_str(rev_, sizeof(rev_), rev);
    copy_str(name_, sizeof(name_), name ? name : "");
  }

  ~TapPopup() override { plugin_->end_question(number_); }

  void open(const tessera::PopupContext &c) override {
    const int gap = ui::px(12), key_h = ui::mm(9);
    const int text_h = question_height(ui::line_height(Font::TITLE), c.key);
    question_ = ui::text(c.parent, Font::TITLE, theme::INK);
    lv_obj_set_size(question_, c.width - c.corner, text_h);
    lv_obj_set_pos(question_, 0, 0);
    if (name_[0]) {
      std::string q = plugin_->text("tap_question_named");
      const auto pos = q.find("{name}");
      if (pos != std::string::npos) q.replace(pos, 6, name_);
      ui::set_text(question_, q.c_str());
    } else {
      ui::set_text(question_, plugin_->text("tap_question"));
    }
    const int key_w = (c.width - gap) / 2;
    cancel_.make(c.parent, theme::BUTTON, theme::INK, plugin_->text("cancel"));
    yes_.make(c.parent, theme::ACCENT, theme::ON_ACCENT, plugin_->text("switch"));
    cancel_.place(0, text_h + gap, key_w, key_h);
    yes_.place(c.width - key_w, text_h + gap, key_w, key_h);
  }

  void on_theme() override {
    ui::set_color(question_, theme::INK);
    cancel_.paint(theme::BUTTON, theme::INK);
    yes_.paint(theme::ACCENT, theme::ON_ACCENT);
  }

  // Another drawing came while it was open: the index may mean another part there.
  void on_state(JsonObjectConst data) override { close_when_gone(plugin_, data, rev_); }

  // Once only: a second tap before the core has closed the popup sends nothing again.
  void on_tap() override {
    if (done_) return;
    const auto at = tessera::tap_point();
    const bool yes = yes_.hit(at.x, at.y);
    if (!yes && !cancel_.hit(at.x, at.y)) return;
    done_ = true;
    if (yes) plugin_->tell_tap(entity_, rev_, index_, send_tap(entity_, rev_, index_));
    tessera::close_popup(plugin_);
  }

 private:
  HvacDrawerPlugin *plugin_;
  int index_;
  uint32_t number_;
  char entity_[ENTITY_BYTES] = {};
  char rev_[9] = {};
  char name_[NAME_BYTES] = {};
  lv_obj_t *question_ = nullptr;
  PopupKey cancel_, yes_;
  bool done_ = false;  // a key was tapped, the popup is closing
};

// Shows the list of active alarm names for an A bell (fmt 3).
class AlarmListPopup : public tessera::Popup {
 public:
  AlarmListPopup(HvacDrawerPlugin *plugin, const char *lines) : plugin_(plugin) {
    copy_str(lines_, sizeof(lines_), lines ? lines : "");
  }
  void open(const tessera::PopupContext &c) override {
    const int gap = ui::px(8), title_h = ui::line_height(Font::TITLE);
    title_ = ui::text(c.parent, Font::TITLE, theme::INK);
    lv_obj_set_size(title_, c.width - c.corner, title_h);
    lv_obj_set_pos(title_, 0, 0);
    ui::set_text(title_, plugin_->text("alarm_list_title"));
    const ListLayout list = list_layout(lines_, c.width, c.height, c.key, c.corner, title_h, gap, ui::line_height(Font::BODY),
                                        [](const char *name) { return ui::text_width(name, Font::BODY); });
    for (int i = 0; i < list.columns; ++i) {
      body_[i] = ui::text(c.parent, Font::BODY, theme::INK);
      lv_obj_set_size(body_[i], list.width, list.height[i]);
      lv_obj_set_pos(body_[i], i * list.step, list.top);
    }
    // Without the line break between the two columns.
    const std::string names = lines_;
    ui::set_text(body_[0], list.columns > 1 ? names.substr(0, list.split - 1) : names);
    if (list.columns > 1) ui::set_text(body_[1], names.substr(list.split));
  }
  void on_theme() override {
    ui::set_color(title_, theme::INK);
    for (lv_obj_t *body : body_)
      if (body) ui::set_color(body, theme::INK);
  }
  void on_tap() override { tessera::close_popup(plugin_); }

 private:
  HvacDrawerPlugin *plugin_;
  char lines_[ALARM_LINES_BYTES] = {};
  lv_obj_t *title_ = nullptr, *body_[2] = {};
};

// Opens on tap of a V value with trend:1 (fmt 3). Asks the integration via tessera::send()
// for compacted history points (hvac_drawer/history) without exposing sensor entity_ids.
// Draws the polyline directly via LV_EVENT_DRAW_MAIN so lv_chart is not needed.
class TrendPopup : public tessera::Popup, public HvacDrawerPlugin::TrendListener {
 public:
  TrendPopup(HvacDrawerPlugin *plugin, const char *entity, const char *rev, int slot)
      : plugin_(plugin), slot_(slot) {
    copy_str(entity_, sizeof(entity_), entity);
    copy_str(rev_, sizeof(rev_), rev);
  }
  ~TrendPopup() override { plugin_->clear_trend_listener(this); }
  void open(const tessera::PopupContext &c) override {
    const int gap = ui::px(8), title_h = ui::line_height(Font::TITLE), key_h = ui::mm(8);
    const int info_h = ui::line_height(Font::BODY);
    title_ = ui::text(c.parent, Font::TITLE, theme::INK);
    lv_obj_set_size(title_, c.width - c.corner, title_h);
    lv_obj_set_pos(title_, 0, (head_height(title_h, c.key) - title_h) / 2);
    ui::set_text(title_, plugin_->text("trend_loading"));
    const int bw = (c.width - 2 * gap) / 3;
    b1h_.make(c.parent, theme::ACCENT, theme::ON_ACCENT, plugin_->text("trend_1h"));
    b24h_.make(c.parent, theme::BUTTON, theme::INK, plugin_->text("trend_24h"));
    b7d_.make(c.parent, theme::BUTTON, theme::INK, plugin_->text("trend_7d"));
    const int by = head_height(title_h, c.key) + gap;
    b1h_.place(0, by, bw, key_h);
    b24h_.place(bw + gap, by, bw, key_h);
    b7d_.place(2 * (bw + gap), by, bw, key_h);
    status_ = ui::text(c.parent, Font::BODY, theme::MUTED);
    lv_obj_set_size(status_, c.width, info_h);
    lv_obj_set_pos(status_, 0, by + key_h + gap);
    ui::set_text(status_, plugin_->text("trend_loading"));
    const int plot_y = by + key_h + gap + info_h + ui::px(4);
    const int avail_h = c.height - plot_y;
    const int want_h = ui::mm(48);
    const int plot_h = avail_h > 0 ? (avail_h < want_h ? avail_h : want_h) : ui::mm(12);
    plot_ = ui::block(c.parent, theme::CARD);
    lv_obj_set_size(plot_, c.width, plot_h);
    lv_obj_set_pos(plot_, 0, plot_y);
    lv_obj_set_style_border_color(plot_, ui::color(theme::MUTED), 0);
    lv_obj_set_style_border_width(plot_, 1, 0);
    lv_obj_add_event_cb(plot_, draw_plot_cb, LV_EVENT_DRAW_MAIN, this);
    plugin_->set_trend_listener(this);
    const auto &last = plugin_->history_ask();
    if (last.slot == slot_ && !std::strcmp(last.entity.c_str(), entity_)) pace_.sent(last.ms);
    request_history(24);
  }
  void on_theme() override {
    ui::set_color(title_, theme::INK);
    ui::set_color(status_, theme::MUTED);
    if (plot_) {
      lv_obj_set_style_bg_color(plot_, ui::color(theme::CARD), 0);
      lv_obj_set_style_border_color(plot_, ui::color(theme::MUTED), 0);
      lv_obj_invalidate(plot_);
    }
    paint_buttons();
  }
  void on_tap() override {
    const auto at = tessera::tap_point();
    if (b1h_.hit(at.x, at.y)) request_history(1);
    else if (b24h_.hit(at.x, at.y)) request_history(24);
    else if (b7d_.hit(at.x, at.y)) request_history(168);
  }
  void on_interval(uint32_t) override { ask_in_turn(); }
  void on_history(JsonObjectConst msg) override {
    if (!req_id_ || (msg["re"] | 0u) != req_id_) return;  // none is awaited, or it is of a span chosen before
    req_id_ = 0;
    if (!(msg["ok"] | false)) {
      if (!pace_.refused(msg["error"] | "")) no_data();
      return;
    }
    JsonObjectConst res = msg["result"];
    const char *name = res["name"] | "";
    const char *unit = res["unit"] | "";
    min_ = clean_number(res["min"] | 0.0);
    max_ = clean_number(res["max"] | 0.0);
    if (name[0]) ui::set_text(title_, name);
    char info[224];
    format_extremes(min_, max_, unit, decimal_sign(res["decimal"] | ""), info, sizeof(info));
    ui::set_text(status_, info);
    JsonArrayConst pts = res["p"];
    count_ = 0;
    if (!pts.isNull()) {
      const int n = static_cast<int>(pts.size() > 60 ? 60 : pts.size());
      for (int i = 0; i < n; ++i) {
        has_[i] = !pts[i].isNull();
        pts_[i] = has_[i] ? (pts[i] | 0.0f) : 0.0f;
      }
      count_ = n;
    }
    if (plot_) lv_obj_invalidate(plot_);
  }

 private:
  static void draw_plot_cb(lv_event_t *ev) {
    auto *self = static_cast<TrendPopup *>(lv_event_get_user_data(ev));
    lv_layer_t *layer = lv_event_get_layer(ev);
    lv_obj_t *obj = static_cast<lv_obj_t *>(lv_event_get_target(ev));
    if (!self || !layer || !obj || self->count_ < 2) return;
    lv_area_t at;
    lv_obj_get_coords(obj, &at);
    const int pad = ui::px(6);
    const int w = lv_area_get_width(&at) - 2 * pad;
    const int h = lv_area_get_height(&at) - 2 * pad;
    if (w <= 0 || h <= 0) return;
    const double span = self->max_ > self->min_ ? self->max_ - self->min_ : 1.0;
    const bool flat = self->max_ <= self->min_;
    Pen pen{layer};
    const lv_color_t line_color = ui::color(theme::ACCENT);
    const int stroke = ui::px(2) < 1 ? 1 : ui::px(2);
    int prev_x = 0, prev_y = 0;
    bool have_prev = false;
    for (int i = 0; i < self->count_; ++i) {
      if (!self->has_[i]) continue;
      const int x = at.x1 + pad + (i * w) / (self->count_ - 1);
      const double norm = flat ? 0.5 : (self->pts_[i] - self->min_) / span;
      const int y = at.y2 - pad - static_cast<int>(norm * h);
      if (have_prev) pen.line(prev_x, prev_y, x, y, stroke, line_color);
      prev_x = x;
      prev_y = y;
      have_prev = true;
    }
  }
  void paint_buttons() {
    b1h_.paint(hours_ == 1 ? theme::ACCENT : theme::BUTTON, hours_ == 1 ? theme::ON_ACCENT : theme::INK);
    b24h_.paint(hours_ == 24 ? theme::ACCENT : theme::BUTTON, hours_ == 24 ? theme::ON_ACCENT : theme::INK);
    b7d_.paint(hours_ == 168 ? theme::ACCENT : theme::BUTTON, hours_ == 168 ? theme::ON_ACCENT : theme::INK);
  }
  // The curve that shows stays until the new one comes.
  void request_history(int hours) {
    hours_ = hours;
    paint_buttons();
    ui::set_text(status_, plugin_->text("trend_loading"));
    req_id_ = 0;
    pace_.want();
    ask_in_turn();
  }
  void ask_in_turn() {
    const uint32_t now = esphome::millis();
    if (!pace_.due(now)) return;
    JsonDocument req;
    req["ask"] = "hvac_drawer/history";
    req["data"]["entity_id"] = entity_;
    req["data"]["rev"] = rev_;
    req["data"]["slot"] = slot_;
    req["data"]["hours"] = hours_;
    pace_.sent(now);
    req_id_ = tessera::send(plugin_, req.as<JsonObjectConst>());
    if (req_id_) plugin_->tell_history(entity_, slot_, now);
    else no_data();
  }
  void no_data() {
    count_ = 0;
    if (plot_) lv_obj_invalidate(plot_);
    ui::set_text(status_, plugin_->text("trend_no_data"));
  }
  HvacDrawerPlugin *plugin_;
  int slot_;
  int hours_ = 24;
  uint32_t req_id_ = 0;  // the request whose answer is awaited, 0 for none
  HistoryPace pace_;
  int count_ = 0;
  double min_ = 0.0, max_ = 0.0;
  float pts_[60] = {};
  bool has_[60] = {};
  char entity_[ENTITY_BYTES] = {};
  char rev_[9] = {};
  lv_obj_t *title_ = nullptr, *status_ = nullptr, *plot_ = nullptr;
  PopupKey b1h_, b24h_, b7d_;
};

// Option picker popup for select / input_select tap areas (issue #52).
class SelectPopup : public tessera::Popup, public HvacDrawerPlugin::SelectListener {
 public:
  SelectPopup(HvacDrawerPlugin *plugin, const char *entity, const char *rev, int index, uint32_t question,
              const char *name = "")
      : plugin_(plugin), index_(index), question_(question) {
    copy_str(entity_, sizeof(entity_), entity);
    copy_str(rev_, sizeof(rev_), rev);
    copy_str(name_, sizeof(name_), name ? name : "");
  }
  ~SelectPopup() override {
    plugin_->clear_select_listener(this);
    plugin_->end_question(question_);
  }
  void on_state(JsonObjectConst data) override { close_when_gone(plugin_, data, rev_); }
  void open(const tessera::PopupContext &c) override {
    width_ = c.width;
    height_ = c.height;
    const int title_h = ui::line_height(Font::TITLE);
    title_ = ui::text(c.parent, Font::TITLE, theme::INK);
    lv_obj_set_size(title_, c.width - c.corner, title_h);
    lv_obj_set_pos(title_, 0, (head_height(title_h, c.key) - title_h) / 2);
    ui::set_text(title_, name_[0] ? name_ : plugin_->text("select_title"));
    top_y_ = head_height(title_h, c.key) + ui::px(10);
    status_ = ui::text(c.parent, Font::BODY, theme::MUTED);
    lv_obj_set_size(status_, c.width, ui::line_height(Font::BODY));
    lv_obj_set_pos(status_, 0, top_y_);
    ui::set_text(status_, plugin_->text("select_loading"));
    for (PopupKey &key : keys_) {
      key.make(c.parent, theme::BUTTON, theme::INK, "");
      key.hide();
    }
    plugin_->set_select_listener(this);
    JsonDocument req;
    req["ask"] = "hvac_drawer/options";
    req["data"]["entity_id"] = entity_;
    req["data"]["rev"] = rev_;
    req["data"]["index"] = index_;
    req_id_ = tessera::send(plugin_, req.as<JsonObjectConst>());
    if (!req_id_) ui::set_text(status_, plugin_->text("select_no_options"));
  }
  void on_theme() override {
    ui::set_color(title_, theme::INK);
    ui::set_color(status_, theme::MUTED);
    for (int i = 0; i < count_; ++i) {
      const bool cur = std::strcmp(opts_[i], current_) == 0;
      keys_[i].paint(cur ? theme::ACCENT : theme::BUTTON, cur ? theme::ON_ACCENT : theme::INK);
    }
  }
  void on_options(JsonObjectConst msg) override {
    if ((msg["re"] | 0u) != req_id_) return;
    if (!(msg["ok"] | false)) {
      ui::set_text(status_, plugin_->text("select_no_options"));
      return;
    }
    JsonObjectConst res = msg["result"];
    const char *name = res["name"] | "";
    const char *cur = res["current"] | "";
    if (name[0]) ui::set_text(title_, name);
    copy_str(current_, sizeof(current_), cur);
    JsonArrayConst arr = res["options"];
    if (arr.isNull() || arr.size() == 0) {
      ui::set_text(status_, plugin_->text("select_no_options"));
      return;
    }
    show(status_, false);
    const int n = static_cast<int>(arr.size() > MAX_OPTS ? MAX_OPTS : arr.size());
    count_ = 0;
    for (int i = 0; i < n; ++i) {
      const char *opt = arr[i] | "";
      if (!opt[0] || std::strlen(opt) >= OPT_BYTES) continue;
      copy_str(opts_[count_], sizeof(opts_[count_]), opt);
      ++count_;
    }
    if (!count_) {
      show(status_, true);
      ui::set_text(status_, plugin_->text("select_no_options"));
      return;
    }
    const OptionGrid grid = option_grid(count_, width_, height_, top_y_, ui::px(8), ui::px(4), ui::mm(9), ui::mm(4));
    for (int i = 0; i < count_; ++i) {
      const bool active = std::strcmp(opts_[i], current_) == 0;
      const Rect at = grid.key(i);
      keys_[i].place(at.x, at.y, at.w, at.h);
      keys_[i].show_as(opts_[i], active ? theme::ACCENT : theme::BUTTON, active ? theme::ON_ACCENT : theme::INK);
    }
  }
  void on_tap() override {
    if (done_) return;
    const auto at = tessera::tap_point();
    for (int i = 0; i < count_; ++i) {
      if (keys_[i].hit(at.x, at.y)) {
        done_ = true;
        const bool went = send_select(entity_, rev_, index_, opts_[i]);
        // The option that is on already changes nothing, so there is no change to wait for.
        if (!went || std::strcmp(opts_[i], current_) != 0) plugin_->tell_tap(entity_, rev_, index_, went);
        tessera::close_popup(plugin_);
        return;
      }
    }
  }

 private:
  static constexpr int MAX_OPTS = 12;
  static constexpr int OPT_BYTES = 64;
  HvacDrawerPlugin *plugin_;
  int index_;
  uint32_t question_;
  uint32_t req_id_ = 0;
  int width_ = 0, height_ = 0, top_y_ = 0, count_ = 0;
  char entity_[ENTITY_BYTES] = {};
  char rev_[9] = {};
  char name_[NAME_BYTES] = {};
  char current_[OPT_BYTES] = {};
  char opts_[MAX_OPTS][OPT_BYTES] = {};
  lv_obj_t *title_ = nullptr, *status_ = nullptr;
  PopupKey keys_[MAX_OPTS];
  bool done_ = false;
};

// Numeric setpoint adjuster popup for number / input_number tap areas (issue #57).
class NumberPopup : public tessera::Popup, public HvacDrawerPlugin::NumberListener {
 public:
  NumberPopup(HvacDrawerPlugin *plugin, const char *entity, const char *rev, int index, uint32_t question,
              const char *name = "")
      : plugin_(plugin), index_(index), question_(question) {
    copy_str(entity_, sizeof(entity_), entity);
    copy_str(rev_, sizeof(rev_), rev);
    copy_text(name_, sizeof(name_), name);
  }
  ~NumberPopup() override {
    plugin_->clear_number_listener(this);
    plugin_->end_question(question_);
  }
  void on_state(JsonObjectConst data) override { close_when_gone(plugin_, data, rev_); }
  void open(const tessera::PopupContext &c) override {
    parent_ = c.parent;
    width_ = c.width;
    height_ = c.height;
    const int title_h = ui::line_height(Font::TITLE);
    title_ = ui::text(c.parent, Font::TITLE, theme::INK);
    lv_obj_set_size(title_, c.width - c.corner, title_h);
    lv_obj_set_pos(title_, 0, 0);
    ui::set_text(title_, name_[0] ? name_ : plugin_->text("number_title"));
    top_y_ = title_h + ui::px(10);
    status_ = ui::text(c.parent, Font::BODY, theme::MUTED);
    lv_obj_set_size(status_, c.width, ui::line_height(Font::BODY));
    lv_obj_set_pos(status_, 0, top_y_);
    ui::set_text(status_, plugin_->text("number_loading"));
    for (PopupKey *key : {&minus_key_, &plus_key_, &cancel_key_, &save_key_}) {
      key->make(c.parent, theme::BUTTON, theme::INK, "");
      key->hide();
    }
    plugin_->set_number_listener(this);
    JsonDocument req;
    req["ask"] = "hvac_drawer/number";
    req["data"]["entity_id"] = entity_;
    req["data"]["rev"] = rev_;
    req["data"]["index"] = index_;
    req_id_ = tessera::send(plugin_, req.as<JsonObjectConst>());
    if (!req_id_) ui::set_text(status_, plugin_->text("number_unavailable"));
  }
  void on_theme() override {
    ui::set_color(title_, theme::INK);
    ui::set_color(status_, theme::MUTED);
    if (value_label_) ui::set_color(value_label_, theme::INK);
    if (range_label_) ui::set_color(range_label_, theme::MUTED);
    if (ready_) {
      minus_key_.paint(theme::BUTTON, theme::INK);
      plus_key_.paint(theme::BUTTON, theme::INK);
      cancel_key_.paint(theme::BUTTON, theme::INK);
      save_key_.paint(theme::ACCENT, theme::ON_ACCENT);
    }
  }
  void on_number(JsonObjectConst msg) override {
    if (ready_ || (msg["re"] | 0u) != req_id_) return;
    if (!(msg["ok"] | false) || !parent_) {
      ui::set_text(status_, plugin_->text("number_unavailable"));
      return;
    }
    JsonObjectConst res = msg["result"];
    const char *name = res["name"] | "";
    if (name[0]) ui::set_text(title_, name);
    if (res["current"].isNull() || res["min"].isNull() || res["max"].isNull()) {
      ui::set_text(status_, plugin_->text("number_unavailable"));
      return;
    }
    const double cur = clean_number(res["current"].as<double>());
    const double mn = clean_number(res["min"].as<double>());
    const double mx = clean_number(res["max"].as<double>());
    const double st = clean_number(res["step"] | 1.0);
    if (!std::isfinite(cur) || !std::isfinite(mn) || !std::isfinite(mx) || !(mx > mn)) {
      ui::set_text(status_, plugin_->text("number_unavailable"));
      return;
    }
    min_ = mn;
    max_ = mx;
    step_ = (std::isfinite(st) && st > 0.0) ? st : 1.0;
    value_ = step_number(cur, 0, min_, max_, step_);
    initial_ = value_;
    changed_ = false;
    copy_text(unit_, sizeof(unit_), res["unit"] | "");
    sign_ = decimal_sign(res["decimal"] | "");

    show(status_, false);
    const int gap = ui::px(8);
    const int val_h = ui::line_height(Font::VALUE);
    const int range_h = ui::line_height(Font::BODY);
    value_label_ = ui::text(parent_, Font::VALUE, theme::INK);
    lv_obj_set_size(value_label_, width_, val_h);
    lv_obj_set_pos(value_label_, 0, top_y_);
    lv_obj_set_style_text_align(value_label_, LV_TEXT_ALIGN_CENTER, 0);

    range_label_ = ui::text(parent_, Font::BODY, theme::MUTED);
    lv_obj_set_size(range_label_, width_, range_h);
    lv_obj_set_pos(range_label_, 0, top_y_ + val_h + ui::px(4));
    lv_obj_set_style_text_align(range_label_, LV_TEXT_ALIGN_CENTER, 0);
    char range_txt[128];
    format_number_range(min_, max_, step_, unit_, range_txt, sizeof(range_txt), sign_);
    ui::set_text(range_label_, range_txt);

    const int keys_top = top_y_ + val_h + range_h + ui::px(14);
    const int avail_h = height_ - keys_top;
    const int want_h = ui::mm(10);
    int key_h = want_h;
    if (avail_h > 0) {
      const int fit_h = (avail_h - gap) / 2;
      if (fit_h < key_h) key_h = fit_h > ui::mm(6) ? fit_h : (fit_h > 0 ? fit_h : ui::mm(6));
    }
    const int key_w = (width_ - gap) / 2;
    const char *minus_txt = ui::covers("\xe2\x88\x92", Font::BODY_LARGE) ? "\xe2\x88\x92" : "-";
    minus_key_.place(0, keys_top, key_w, key_h);
    minus_key_.show_as(minus_txt, theme::BUTTON, theme::INK);
    plus_key_.place(key_w + gap, keys_top, key_w, key_h);
    plus_key_.show_as("+", theme::BUTTON, theme::INK);

    const int row2_y = keys_top + key_h + gap;
    cancel_key_.place(0, row2_y, key_w, key_h);
    cancel_key_.show_as(plugin_->text("cancel"), theme::BUTTON, theme::INK);
    save_key_.place(key_w + gap, row2_y, key_w, key_h);
    save_key_.show_as(plugin_->text("number_save"), theme::ACCENT, theme::ON_ACCENT);

    ready_ = true;
    paint_value();
  }
  // Fast taps on - and + all count; on the other two a second one is a bounce.
  bool tap_repeats() override {
    if (done_ || !ready_) return false;
    const auto at = tessera::tap_point();
    return minus_key_.hit(at.x, at.y) || plus_key_.hit(at.x, at.y);
  }
  void on_tap() override {
    if (done_ || !ready_) return;
    const auto at = tessera::tap_point();
    if (minus_key_.hit(at.x, at.y)) {
      const double next = step_number(value_, -1, min_, max_, step_);
      if (next != value_) {
        value_ = next;
        changed_ = value_ != initial_;
        paint_value();
      }
      return;
    }
    if (plus_key_.hit(at.x, at.y)) {
      const double next = step_number(value_, 1, min_, max_, step_);
      if (next != value_) {
        value_ = next;
        changed_ = value_ != initial_;
        paint_value();
      }
      return;
    }
    if (cancel_key_.hit(at.x, at.y)) {
      done_ = true;
      tessera::close_popup(plugin_);
      return;
    }
    if (save_key_.hit(at.x, at.y)) {
      done_ = true;
      if (changed_) plugin_->tell_tap(entity_, rev_, index_, send_number(entity_, rev_, index_, value_), value_);
      tessera::close_popup(plugin_);
      return;
    }
  }

 private:
  void paint_value() {
    if (!value_label_) return;
    char buf[64];
    format_number(value_, step_, unit_, buf, sizeof(buf), sign_);
    ui::set_text(value_label_, buf);
  }
  HvacDrawerPlugin *plugin_;
  int index_;
  uint32_t question_;
  uint32_t req_id_ = 0;
  int width_ = 0, height_ = 0, top_y_ = 0;
  double min_ = 0.0, max_ = 100.0, step_ = 1.0, value_ = 0.0, initial_ = 0.0;
  char entity_[ENTITY_BYTES] = {};
  char rev_[9] = {};
  char name_[NAME_BYTES] = {};
  char unit_[20] = {};
  char sign_ = '.';  // the decimal sign
  lv_obj_t *parent_ = nullptr, *title_ = nullptr, *status_ = nullptr;
  lv_obj_t *value_label_ = nullptr, *range_label_ = nullptr;
  PopupKey minus_key_, plus_key_, cancel_key_, save_key_;
  bool ready_ = false;
  bool changed_ = false;
  bool done_ = false;
};

bool PictureView::tap(int x, int y) {
  const int index = hit_tap(doc_, map_, x, y, finger());
  if (index >= 0) {
    const bool select = doc_.taps[index].is_select, number = doc_.taps[index].is_number;
    if (!select && !number && !doc_.taps[index].confirm) {
      sent(index, send_tap(entity_, doc_.rev, index));
      return true;
    }
    HvacDrawerPlugin *plugin = plugin_;
    const std::string entity = entity_, rev = doc_.rev, tname = doc_.taps[index].name;
    const uint32_t question = plugin_->ask(this);
    mark_question(index);
    auto make = [plugin, entity, rev, index, question, tname, select, number]() -> tessera::Popup * {
      if (select) return new SelectPopup(plugin, entity.c_str(), rev.c_str(), index, question, tname.c_str());
      if (number) return new NumberPopup(plugin, entity.c_str(), rev.c_str(), index, question, tname.c_str());
      return new TapPopup(plugin, entity.c_str(), rev.c_str(), index, question, tname.c_str());
    };
    if (!tessera::show_popup(plugin_, make, select || number ? tessera::PopupWidth::WIDE : tessera::PopupWidth::ALERT))
      plugin_->end_question(question);
    return true;
  }
  // A bell with alarms lists their names, or says how many there are when it has no name to show.
  for (int i = 0; i < doc_.slot_count; ++i) {
    if (doc_.slots[i].kind != 'A') continue;
    const Rect r = rect(i);
    if (x < r.x || x >= r.x + r.w || y < r.y || y >= r.y + r.h) continue;
    char lines[ALARM_LINES_BYTES];
    const BellList list = bell_list(doc_, i, lines, sizeof(lines));
    if (!list.names && !list.count) continue;
    HvacDrawerPlugin *plugin = plugin_;
    const std::string text =
        list.names ? std::string(lines) : tessera::fill(plugin_->text("alarm_list_count"), "count", std::to_string(list.count));
    tessera::show_popup(plugin_, [plugin, text]() { return new AlarmListPopup(plugin, text.c_str()); });
    return true;
  }
  // Check V values with trend:1 (fmt 3) for trend popup.
  for (int i = 0; i < doc_.slot_count; ++i) {
    if (doc_.slots[i].kind != 'V' || !doc_.slots[i].has_trend) continue;
    const Rect r = rect(i);
    if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) {
      HvacDrawerPlugin *plugin = plugin_;
      const std::string entity = entity_, rev = doc_.rev;
      tessera::show_popup(plugin_, [plugin, entity, rev, i]() {
        return new TrendPopup(plugin, entity.c_str(), rev.c_str(), i);
      }, tessera::PopupWidth::WIDE);
      return true;
    }
  }
  return false;
}

class PictureTile : public tessera::Tile {
 public:
  explicit PictureTile(HvacDrawerPlugin *plugin) : plugin_(plugin) {}

  void create(const tessera::TileContext &c) override {
    tile_ = c.tile;
    full_ = c.full;
    copy_str(entity_, sizeof(entity_), c.entity);
    view_.create(c.parent, c.width, c.height, plugin_, c.entity, true);
  }
  void on_state(JsonObjectConst data) override { view_.update(data); }
  void on_tick(uint32_t) override { view_.tick(); }
  void on_theme() override { view_.on_theme(); }
  void on_picture(lv_obj_t *place, PictureState state) override { view_.on_picture(place, state); }
  // A tap beside every area opens the card, unless the tile is the whole page already.
  void on_tap() override {
    const auto at = tessera::tap_point();
    if (view_.tap(at.x, at.y) || full_ || !view_.drawn()) return;
    tessera::open_card(plugin_->plugin_id(), "picture_card", entity_, tile_);
  }

 private:
  HvacDrawerPlugin *plugin_;
  int tile_ = -1;
  bool full_ = false;
  char entity_[ENTITY_BYTES] = {};
  PictureView view_;
};

class PictureCard : public tessera::Card {
 public:
  explicit PictureCard(HvacDrawerPlugin *plugin) : plugin_(plugin) {}

  void open(const tessera::CardContext &c) override {
    view_.create(c.parent, c.width, c.height, plugin_, c.entity, false);
  }
  void on_state(JsonObjectConst data) override { view_.update(data); }
  void on_tick(uint32_t) override { view_.tick(); }
  void on_theme() override { view_.on_theme(); }
  void on_picture(lv_obj_t *place, PictureState state) override { view_.on_picture(place, state); }
  void on_tap() override {
    const auto at = tessera::tap_point();
    view_.tap(at.x, at.y);
  }

 private:
  HvacDrawerPlugin *plugin_;
  PictureView view_;
};

}  // namespace

uint32_t HvacDrawerPlugin::ask(Asker *asker) {
  if (asker_) end_question(question_);
  asker_ = asker;
  return ++question_;
}

void HvacDrawerPlugin::end_question(uint32_t number) {
  if (number != question_ || !asker_) return;
  Asker *asker = asker_;
  asker_ = nullptr;
  asker->question_over();
}

void HvacDrawerPlugin::forget_question(const Asker *asker) {
  if (asker_ == asker) asker_ = nullptr;
}

void HvacDrawerPlugin::tell_tap(const char *entity, const char *rev, int index, bool sent, double value) {
  ++sent_tap_.number;
  sent_tap_.entity = entity;
  sent_tap_.rev = rev;
  sent_tap_.index = index;
  sent_tap_.sent = sent;
  sent_tap_.value = value;
}

void HvacDrawerPlugin::add_display() {
  add_tile("picture", [this]() { return new PictureTile(this); });
  add_card("picture_card", [this]() { return new PictureCard(this); }, true);
}

}  // namespace hvac_drawer
