#include "hvac_picture_test.h"

#include <cinttypes>
#include <cstdio>
#include <string>

#include "esphome/core/hal.h"
#ifdef USE_ESP32
#include <esp_heap_caps.h>
#endif

namespace hvac_picture_test {

namespace {

namespace ui = tessera::ui;
using tessera::Font;
using tessera::PictureState;
using tessera::Tone;

// Raise `v` when a picture changes: the app keeps a picture by its address for hours.
constexpr const char *URL_DARK =
    "https://raw.githubusercontent.com/nomadbeni/tessera-hvac-drawer/proba-kepes-hatter/proba/kepes_hatter/kep/sotet.png?v=1";
constexpr const char *URL_LIGHT =
    "https://raw.githubusercontent.com/nomadbeni/tessera-hvac-drawer/proba-kepes-hatter/proba/kepes_hatter/kep/vilagos.png?v=1";

void show(lv_obj_t *obj, bool visible) {
  if (visible) lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

void let_taps_through(lv_obj_t *obj) {
  lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

// An object that shows nothing of itself, over the whole tile.
lv_obj_t *sheet(lv_obj_t *parent, int width, int height) {
  lv_obj_t *obj = lv_obj_create(parent);
  lv_obj_remove_style_all(obj);
  lv_obj_set_size(obj, width, height);
  lv_obj_set_pos(obj, 0, 0);
  let_taps_through(obj);
  return obj;
}

// One place over the whole tile, its request and what came of it.
class PicturePlace {
 public:
  void create(const tessera::TileContext &context) {
    width_ = context.width;
    height_ = context.height;
    if (!ui::pictures()) return;
    place_ = ui::picture(context.parent, tessera::Placeholder::NONE);
    lv_obj_set_size(place_, width_, height_);
    lv_obj_set_pos(place_, 0, 0);
    lv_obj_set_style_radius(place_, 0, 0);  // square corners: the calibration marks stand near them
  }
  void ask(const std::string &url) {
    if (!place_) return;
    waiting_ = true;
    before_tick_ = false;
    asked_ms_ = esphome::millis();
    ui::set_picture(place_, url, tessera::Fit::CONTAIN);
  }
  // The tile is back on the glass. Pages are made before they are shown, and nothing is asked for until then.
  void restart() {
    if (!shown()) asked_ms_ = esphome::millis();
  }
  // `away`: it came before the first tick on the glass, so within the first second there.
  void on_picture(lv_obj_t *place, PictureState state, bool away) {
    if (!place_ || place != place_) return;
    if (waiting_ || (state == PictureState::SHOWN && state_ != PictureState::SHOWN)) {
      took_ms_ = away ? 1000 : esphome::millis() - asked_ms_;
      before_tick_ = away;
    }
    waiting_ = false;
    state_ = state;
  }
  bool shown() const { return place_ && !waiting_ && state_ == PictureState::SHOWN; }

  // The frame the picture really has in the tile. A board with little memory gets a smaller one, centred in the place.
  void frame(int *x, int *y, int *w, int *h) const {
    *x = *y = 0;
    *w = width_;
    *h = height_;
    if (!shown()) return;
    lv_obj_t *image = lv_obj_get_child(place_, 0);
    if (!image) return;
    lv_area_t in, out;
    lv_obj_get_coords(place_, &out);
    lv_obj_get_coords(image, &in);
    if (lv_area_get_width(&in) < 2 || lv_area_get_height(&in) < 2) return;
    *x = in.x1 - out.x1;
    *y = in.y1 - out.y1;
    *w = lv_area_get_width(&in);
    *h = lv_area_get_height(&in);
  }

  // "Kép: látszik, 1234 ms"
  std::string line(const tessera::Plugin *plugin) const {
    if (!place_) return plugin->text("pic_unsupported");
    char out[96];
    if (waiting_) {
      snprintf(out, sizeof(out), "%s %" PRIu32 " ms", plugin->text("pic_waiting"), esphome::millis() - asked_ms_);
      return out;
    }
    const char *key = state_ == PictureState::SHOWN ? "pic_shown" : state_ == PictureState::NONE ? "pic_none" : "pic_failed";
    snprintf(out, sizeof(out), "%s %s%" PRIu32 " ms", plugin->text(key), before_tick_ ? "< " : "", took_ms_);
    return out;
  }

 private:
  lv_obj_t *place_ = nullptr;
  int width_ = 0, height_ = 0;
  uint32_t asked_ms_ = 0, took_ms_ = 0;
  bool waiting_ = true, before_tick_ = false;
  PictureState state_ = PictureState::NONE;
};

// ---- The test picture with the live layer over it ----

class PictureTile : public tessera::Tile {
 public:
  explicit PictureTile(PictureTestPlugin *plugin) : plugin_(plugin) {}

  ~PictureTile() override {
    if (display_) lv_display_remove_event_cb_with_user_data(display_, &PictureTile::render_cb, this);
  }

  void create(const tessera::TileContext &context) override {
    width_ = context.width;
    height_ = context.height;
    picture_.create(context);

    // Covers the picture in the mode without it. Hiding the place would drop the picture, and its request with it.
    cover_ = ui::block(context.parent, theme::CARD);
    lv_obj_set_style_radius(cover_, 0, 0);
    lv_obj_set_size(cover_, width_, height_);
    lv_obj_set_pos(cover_, 0, 0);
    let_taps_through(cover_);

    drawing_ = sheet(context.parent, width_, height_);
    lv_obj_add_event_cb(drawing_, &PictureTile::draw_cb, LV_EVENT_DRAW_MAIN_END, this);

    values_ = sheet(context.parent, width_, height_);
    for (int i = 0; i < count_of(CHIPS); ++i) {
      caption_[i] = ui::label(values_, Font::TITLE, theme::MUTED);
      value_[i] = ui::label(values_, Font::HEADLINE, theme::INK);
      second_[i] = ui::label(values_, Font::BODY_LARGE, theme::MUTED);
      ui::set_text(caption_[i], plugin_->text(CHIPS[i].caption));
      ui::set_text(second_[i], plugin_->text(CHIPS[i].fast ? "second_live" : "second_still"));
    }
    for (auto &label : small_) label = ui::label(values_, Font::BODY, theme::INK);
    sample_ = ui::label(values_, Font::BODY, theme::INK);
    ui::set_text(sample_, plugin_->text("sample"));

    strip_ = ui::block(context.parent, theme::KEY);
    lv_obj_set_style_radius(strip_, ui::px(6), 0);
    let_taps_through(strip_);
    strip_text_ = ui::text(strip_, Font::BODY_LARGE, theme::INK);

    display_ = lv_obj_get_display(context.parent);
    if (display_) {
      lv_display_add_event_cb(display_, &PictureTile::render_cb, LV_EVENT_RENDER_START, this);
      lv_display_add_event_cb(display_, &PictureTile::render_cb, LV_EVENT_RENDER_READY, this);
    }

    dark_ = dark();
    picture_.ask(dark_ ? URL_DARK : URL_LIGHT);
    lay_out();
    write_values(true);
    apply_mode();
    presence_.last_ms = esphome::millis();
  }

  // Tessera calls on_tick once more right after new data: that one is not a second.
  void on_state(JsonObjectConst) override { extra_tick_ = true; }

  void on_tick(uint32_t) override {
    if (extra_tick_) {
      extra_tick_ = false;
      return;
    }
    if (away()) {
      // What was measured meanwhile belongs to other pages.
      picture_.restart();
      render_.reset();
      plugin_->loop_gap.reset();
    }
    presence_.last_ms = esphome::millis();
    ++step_;
    lay_out();
    if (shows_values(mode_)) {
      write_values(false);
      if (step_ % MARK_EVERY == 0) touch_mark(mark_turn(step_));
    }
    if (shows_flow(mode_)) touch_flow();
    write_strip();
    render_.next_second();
    plugin_->loop_gap.next_second();
  }

  void on_theme() override {
    for (int i = 0; i < count_of(CHIPS); ++i) {
      ui::set_color(caption_[i], theme::MUTED);
      ui::set_color(value_[i], theme::INK);
      ui::set_color(second_[i], theme::MUTED);
    }
    for (auto *label : small_) ui::set_color(label, theme::INK);
    ui::set_color(sample_, theme::INK);
    ui::set_color(strip_text_, theme::INK);
    ui::set_fill(cover_, Tone::NORMAL, theme::CARD);
    ui::set_fill(strip_, Tone::NORMAL, theme::KEY);
    lv_obj_invalidate(drawing_);
    if (dark() == dark_) return;
    dark_ = !dark_;
    picture_.ask(dark_ ? URL_DARK : URL_LIGHT);
  }

  void on_tap() override {
    mode_ = next_mode(mode_);
    render_.reset();
    plugin_->loop_gap.reset();
    write_values(true);
    apply_mode();
  }

  void on_picture(lv_obj_t *place, PictureState state) override {
    picture_.on_picture(place, state, away());
    write_strip();  // the new frame is read at the next tick, once it is laid out
  }

 private:
  // The API does not say which look is on: a dark card has a dark colour.
  static bool dark() { return lv_color_brightness(ui::color(theme::CARD)) < 128; }

  bool away() const { return presence_.was_away(esphome::millis(), plugin_->loop_gap.longest / 1000); }

  void apply_mode() {
    show(cover_, hides_picture(mode_));
    show(values_, shows_values(mode_));
    show(drawing_, shows_crosses(mode_));  // crosses are in every mode that draws anything
    lv_obj_invalidate(drawing_);
    write_strip();
  }

  // Puts everything where the picture's pixels are, when that has changed.
  void lay_out() {
    int x, y, w, h;
    picture_.frame(&x, &y, &w, &h);
    const Mapping m = contain(x, y, w, h);
    if (laid_ && m.ox == map_.ox && m.oy == map_.oy && m.w == map_.w && m.h == map_.h) return;
    laid_ = true;
    map_ = m;
    const int pad = len(12), room = len(CHIP_W) - pad - len(6);
    const int caption_h = ui::line_height(Font::TITLE), value_h = ui::line_height(Font::HEADLINE);
    for (int i = 0; i < count_of(CHIPS); ++i) {
      const int left = px(CHIPS[i].x) + pad;
      int top = py(CHIPS[i].y) + len(3);
      put(caption_[i], left, top, room);
      put(value_[i], left, top += caption_h, room);
      put(second_[i], left, top + value_h, room);
    }
    for (int i = 0; i < SMALL_COUNT; ++i)
      put(small_[i], px(SMALL_X + i % SMALL_COLS * SMALL_DX), py(SMALL_Y + i / SMALL_COLS * SMALL_DY), len(SMALL_DX - 4));
    put(sample_, px(SAMPLE_AT.x), py(SAMPLE_AT.y), len(330));

    const int inset = ui::px(8);
    int strip_w = len(450) > ui::px(450) ? len(450) : ui::px(450);
    const int strip_x = px(44), strip_h = STRIP_LINES * ui::line_height(Font::BODY_LARGE) + ui::px(8);
    if (strip_x + strip_w > width_) strip_w = width_ - strip_x;
    lv_obj_set_pos(strip_, strip_x, py(4));
    lv_obj_set_size(strip_, strip_w, strip_h);
    lv_obj_set_pos(strip_text_, inset, ui::px(4));
    lv_obj_set_size(strip_text_, strip_w - 2 * inset, strip_h - ui::px(4));
    lv_obj_invalidate(drawing_);
  }

  static void put(lv_obj_t *label, int x, int y, int width) {
    lv_obj_set_pos(label, x, y);
    lv_obj_set_width(label, width);  // a fixed width, so a new value redraws one area
  }

  int px(int v) const { return map_x(map_, v); }
  int py(int v) const { return map_y(map_, v); }
  int len(int v) const { return map_len(map_, v); }

  void write_values(bool all) {
    char text[24];
    const char decimal = plugin_->text("decimal")[0];
    for (int i = 0; i < count_of(CHIPS); ++i) {
      if (!all && !CHIPS[i].fast) continue;
      format_value(text, sizeof(text), chip_value(i, step_), CHIPS[i].unit, decimal);
      ui::set_text(value_[i], text);
    }
    for (int i = 0; i < SMALL_COUNT; ++i) {
      if (!all && !small_fast(i)) continue;
      format_value(text, sizeof(text), small_value(i, step_), 'C', decimal);
      ui::set_text(small_[i], text);
    }
  }

  void write_strip() {
    static constexpr const char *MODE_KEYS[MODE_COUNT] = {"mode_all", "mode_picture", "mode_crosses", "mode_live", "mode_no_flow"};
    int fx, fy, fw, fh;
    picture_.frame(&fx, &fy, &fw, &fh);
    char line[112];
    std::string out;
    snprintf(line, sizeof(line), "%d/%d %s\n", int(mode_) + 1, MODE_COUNT, plugin_->text(MODE_KEYS[int(mode_)]));
    out += line;
    const int scale = scale_permille(map_);
    snprintf(line, sizeof(line), "%s %d×%d · %s %d×%d · %d.%d %%\n", plugin_->text("strip_tile"), width_, height_,
             plugin_->text("strip_frame"), fw, fh, scale / 10, scale % 10);
    out += line;
    out += picture_.line(plugin_) + "\n";
    const Meter &gap = plugin_->loop_gap;
    snprintf(line, sizeof(line), "%s %" PRIu32 " ms · max %" PRIu32 " ms · %" PRIu32 "×\n", plugin_->text("strip_render"),
             round_ms(render_.longest), round_ms(render_.peak), render_.count);
    out += line;
    snprintf(line, sizeof(line), "%s %" PRIu32 " ms · max %" PRIu32 " ms", plugin_->text("strip_loop"),
             round_ms(gap.longest), round_ms(gap.peak));
    out += line;
#ifdef USE_ESP32
    snprintf(line, sizeof(line), "\nRAM %u + %u kB", unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
             unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
    out += line;
#endif
    ui::set_text(strip_text_, out);
  }

  static uint32_t round_ms(uint32_t us) { return (us + 500) / 1000; }

  // ---- Redraw only what changed ----

  // `x`, `y` in the tile's pixels.
  void touch(int x, int y, int w, int h) {
    lv_area_t at;
    lv_obj_get_coords(drawing_, &at);
    const lv_area_t area = box(at.x1 + x, at.y1 + y, w, h);
    lv_obj_invalidate_area(drawing_, &area);
  }
  void touch_mark(int i) {
    const int r = len(MARK_R) + 1;
    touch(px(MARKS[i].x) - r, py(MARKS[i].y) - r, 2 * r + 1, 2 * r + 1);
  }
  void touch_flow() {
    flow_runs([this](Pt a, Pt b, int) {
      const int x = px(a.x < b.x ? a.x : b.x), y = py(a.y < b.y ? a.y : b.y), half = len(PIPE_PX) / 2;
      const int w = px(a.x < b.x ? b.x : a.x) - x, h = py(a.y < b.y ? b.y : a.y) - y;
      touch(x - half, y - half, w + 2 * half + 1, h + 2 * half + 1);
    });
  }

  // ---- Measuring ----

  // The display tells when LVGL begins and ends the drawing of everything that changed: the time in between is the
  // drawing and the handing over of its result, not the panel's own refresh.
  static void render_cb(lv_event_t *e) {
    auto *self = static_cast<PictureTile *>(lv_event_get_user_data(e));
    if (!self) return;
    if (lv_event_get_code(e) == LV_EVENT_RENDER_START) {
      self->render_from_us_ = esphome::micros();
      self->rendering_ = true;
    } else if (self->rendering_) {
      self->rendering_ = false;
      self->render_.add(esphome::micros() - self->render_from_us_);
    }
  }

  // ---- Drawing ----

  static constexpr int MARK_R = 13, CROSS_ARM = 8, STRIP_LINES = 6;

  // Draws into one redrawn area and leaves out what lies beside it.
  struct Pen {
    lv_layer_t *layer;
    lv_area_t clip;

    bool sees(const lv_area_t &a) const { return a.x1 <= clip.x2 && a.x2 >= clip.x1 && a.y1 <= clip.y2 && a.y2 >= clip.y1; }
    void fill(const lv_area_t &a, lv_color_t color, int radius = 0) const {
      if (!sees(a)) return;
      lv_draw_rect_dsc_t d;
      lv_draw_rect_dsc_init(&d);
      d.bg_color = color;
      d.bg_opa = LV_OPA_COVER;
      d.radius = radius;
      lv_draw_rect(layer, &d, &a);
    }
    void framed(const lv_area_t &a, lv_color_t color, lv_color_t edge, int width, int radius) const {
      if (!sees(a)) return;
      lv_draw_rect_dsc_t d;
      lv_draw_rect_dsc_init(&d);
      d.bg_color = color;
      d.bg_opa = LV_OPA_COVER;
      d.border_color = edge;
      d.border_opa = LV_OPA_COVER;
      d.border_width = width;
      d.radius = radius;
      lv_draw_rect(layer, &d, &a);
    }
    // An arrow head of `size` from its middle to its tip and its back, pointing to (dx, dy).
    void arrow(int x, int y, int dx, int dy, int size, lv_color_t color) const {
      if (!sees(box(x - size, y - size, 2 * size + 1, 2 * size + 1))) return;
      lv_draw_triangle_dsc_t d;
      lv_draw_triangle_dsc_init(&d);
      d.p[0].x = x + dx * size;
      d.p[0].y = y + dy * size;
      d.p[1].x = x - dx * size - dy * size;
      d.p[1].y = y - dy * size - dx * size;
      d.p[2].x = x - dx * size + dy * size;
      d.p[2].y = y - dy * size + dx * size;
      d.color = color;
      d.opa = LV_OPA_COVER;
      lv_draw_triangle(layer, &d);
    }
  };

  static lv_area_t box(int x, int y, int w, int h) {
    lv_area_t a;
    a.x1 = x;
    a.y1 = y;
    a.x2 = x + w - 1;
    a.y2 = y + h - 1;
    return a;
  }

  static void draw_cb(lv_event_t *e) {
    auto *self = static_cast<PictureTile *>(lv_event_get_user_data(e));
    lv_layer_t *layer = lv_event_get_layer(e);
    if (!self || !layer) return;
    lv_area_t at;
    lv_obj_get_coords(self->drawing_, &at);
    self->draw(Pen{layer, layer->_clip_area}, at.x1, at.y1);
  }

  void draw(const Pen &pen, int ox, int oy) const {
    if (shows_flow(mode_)) draw_flow(pen, ox, oy);
    if (shows_values(mode_)) {
      draw_chips(pen, ox, oy);
      for (int i = 0; i < count_of(MARKS); ++i) draw_mark(pen, ox + px(MARKS[i].x), oy + py(MARKS[i].y), mark_state(i, step_));
    }
    if (!shows_crosses(mode_)) return;
    const lv_color_t color = ui::color(theme::MARK_PURPLE);
    for (const Pt &c : CROSSES) {
      const int x = ox + px(c.x), y = oy + py(c.y);
      pen.fill(box(x - CROSS_ARM, y, 2 * CROSS_ARM + 1, 1), color);
      pen.fill(box(x, y - CROSS_ARM, 1, 2 * CROSS_ARM + 1), color);
    }
  }

  void draw_flow(const Pen &pen, int ox, int oy) const {
    const lv_color_t white = ui::color(theme::ON_ACCENT), dark_edge = ui::color(theme::PRESET_INK_DARK);
    flow_runs([&](Pt a, Pt b, int start) {
      run_dashes(a, b, start, step_, [&](int x, int y, int w, int h) {
        pen.fill(box(ox + px(x), oy + py(y), len(w), len(h)), white);
      });
    });
    for (const Arrow &a : ARROWS) {
      const int x = ox + px(a.x), y = oy + py(a.y);
      pen.arrow(x, y, a.dx, a.dy, len(9), dark_edge);
      pen.arrow(x, y, a.dx, a.dy, len(6), white);
    }
  }

  void draw_chips(const Pen &pen, int ox, int oy) const {
    const lv_color_t fill = ui::color(theme::KEY), edge = ui::color(theme::RAISED_LINE);
    const lv_color_t supply = ui::tone_color(Tone::ALERT, theme::INK), back = ui::color(theme::MARK_BLUE);
    for (const Chip &c : CHIPS) {
      const int x = ox + px(c.x), y = oy + py(c.y), h = len(CHIP_H);
      pen.framed(box(x, y, len(CHIP_W), h), fill, edge, 1, len(8));
      if (c.medium) pen.fill(box(x + len(4), y + len(8), len(4), h - 2 * len(8)), c.medium == 1 ? supply : back, len(2));
    }
  }

  // The three states differ by their sign, not only by their colour: an arrow head, a square, an exclamation mark.
  void draw_mark(const Pen &pen, int x, int y, Mark state) const {
    const int r = len(MARK_R);
    const Tone tone = state == Mark::RUNNING ? Tone::GOOD : state == Mark::FAULT ? Tone::ALERT : Tone::NORMAL;
    const lv_color_t sign = ui::color(theme::ON_ACCENT);
    pen.framed(box(x - r, y - r, 2 * r + 1, 2 * r + 1), ui::tone_color(tone, theme::OFF), ui::color(theme::CARD), 2, LV_RADIUS_CIRCLE);
    if (state == Mark::RUNNING) {
      pen.arrow(x + len(1), y, 1, 0, len(5), sign);
    } else if (state == Mark::STOPPED) {
      pen.fill(box(x - len(4), y - len(4), 2 * len(4) + 1, 2 * len(4) + 1), sign);
    } else {
      pen.fill(box(x - 1, y - len(7), 3, len(9)), sign);
      pen.fill(box(x - 1, y + len(4), 3, 3), sign);
    }
  }

  PictureTestPlugin *plugin_;
  PicturePlace picture_;
  lv_display_t *display_ = nullptr;
  lv_obj_t *cover_ = nullptr, *drawing_ = nullptr, *values_ = nullptr, *strip_ = nullptr, *strip_text_ = nullptr;
  lv_obj_t *caption_[count_of(CHIPS)] = {}, *value_[count_of(CHIPS)] = {}, *second_[count_of(CHIPS)] = {};
  lv_obj_t *small_[SMALL_COUNT] = {}, *sample_ = nullptr;
  int width_ = 0, height_ = 0;
  Mapping map_;
  Mode mode_ = Mode::ALL;
  Meter render_;
  Presence presence_;
  uint32_t step_ = 0, render_from_us_ = 0;
  bool extra_tick_ = false, laid_ = false, dark_ = false, rendering_ = false;
};

// ---- The picture of a Home Assistant image entity ----

class HaPictureTile : public tessera::Tile {
 public:
  explicit HaPictureTile(PictureTestPlugin *plugin) : plugin_(plugin) {}

  void create(const tessera::TileContext &context) override {
    width_ = context.width;
    height_ = context.height;
    chosen_ = context.entity[0] != '\0';
    if (chosen_) picture_.create(context);
    strip_ = ui::block(context.parent, theme::KEY);
    lv_obj_set_style_radius(strip_, ui::px(6), 0);
    lv_obj_set_size(strip_, width_, 2 * ui::line_height(Font::BODY) + ui::px(8));
    lv_obj_align(strip_, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    let_taps_through(strip_);
    text_ = ui::text(strip_, Font::BODY, theme::INK);
    lv_obj_set_pos(text_, ui::px(8), ui::px(4));
    lv_obj_set_size(text_, width_ - ui::px(16), 2 * ui::line_height(Font::BODY));
    if (chosen_) picture_.ask(std::string("/api/image_proxy/") + context.entity);
    presence_.last_ms = esphome::millis();
    write();
  }
  void on_tick(uint32_t) override {
    if (away()) picture_.restart();
    presence_.last_ms = esphome::millis();
    write();
    plugin_->loop_gap.next_second();
  }
  void on_theme() override {
    ui::set_fill(strip_, Tone::NORMAL, theme::KEY);
    ui::set_color(text_, theme::INK);
  }
  void on_picture(lv_obj_t *place, PictureState state) override {
    picture_.on_picture(place, state, away());
    write();
  }

 private:
  bool away() const { return presence_.was_away(esphome::millis(), plugin_->loop_gap.longest / 1000); }
  void write() {
    if (!chosen_) {
      ui::set_text(text_, plugin_->text("no_entity"));
      return;
    }
    int x, y, w, h;
    picture_.frame(&x, &y, &w, &h);
    char line[80];
    snprintf(line, sizeof(line), "%s %d×%d · %s %d×%d\n", plugin_->text("strip_tile"), width_, height_,
             plugin_->text("strip_frame"), w, h);
    ui::set_text(text_, line + picture_.line(plugin_));
  }

  PictureTestPlugin *plugin_;
  PicturePlace picture_;
  lv_obj_t *strip_ = nullptr, *text_ = nullptr;
  Presence presence_;
  int width_ = 0, height_ = 0;
  bool chosen_ = false;
};

}  // namespace

void PictureTestPlugin::setup() {
  add_tile("picture", [this]() { return new PictureTile(this); });
  add_tile("ha_picture", [this]() { return new HaPictureTile(this); });
}

void PictureTestPlugin::loop() {
  const uint32_t now = esphome::micros();
  if (last_loop_us_) loop_gap.add(now - last_loop_us_);
  last_loop_us_ = now;
}

}  // namespace hvac_picture_test
