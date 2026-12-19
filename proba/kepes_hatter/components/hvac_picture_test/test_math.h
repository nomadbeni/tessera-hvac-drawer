#pragma once

// Everything the test tile computes without LVGL: where the picture lands, the invented values, the flow dashes.
// Pure functions over the tables of scene.h.
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "scene.h"

namespace hvac_picture_test {

// ---- Where the picture is ----

// The picture's shown rectangle: `ox`, `oy` its top left corner, `w`, `h` its size.
struct Mapping {
  int ox = 0, oy = 0, w = PIC_W, h = PIC_H;
};

// A picture of PIC_W x PIC_H fitted whole and centred into a frame (Fit::CONTAIN).
constexpr Mapping contain(int frame_x, int frame_y, int frame_w, int frame_h) {
  Mapping m;
  if (frame_w <= 0 || frame_h <= 0) return m;
  if (int64_t(frame_w) * PIC_H <= int64_t(frame_h) * PIC_W) {
    m.w = frame_w;
    m.h = (PIC_H * frame_w + PIC_W / 2) / PIC_W;
  } else {
    m.h = frame_h;
    m.w = (PIC_W * frame_h + PIC_H / 2) / PIC_H;
  }
  m.ox = frame_x + (frame_w - m.w) / 2;
  m.oy = frame_y + (frame_h - m.h) / 2;
  return m;
}

// Where the left (top) edge of the picture's pixel `v` is shown.
constexpr int map_x(const Mapping &m, int v) { return m.ox + (v * m.w + PIC_W / 2) / PIC_W; }
constexpr int map_y(const Mapping &m, int v) { return m.oy + (v * m.h + PIC_H / 2) / PIC_H; }
constexpr int map_len(const Mapping &m, int v) {
  const int scaled = (v * m.w + PIC_W / 2) / PIC_W;
  return v > 0 && scaled < 1 ? 1 : scaled;
}
constexpr int scale_permille(const Mapping &m) { return (m.w * 1000 + PIC_W / 2) / PIC_W; }

// ---- The modes a tap steps through ----

enum class Mode : uint8_t { ALL, PICTURE, CROSSES, LIVE, NO_FLOW };
constexpr int MODE_COUNT = 5;
constexpr Mode next_mode(Mode m) { return Mode((int(m) + 1) % MODE_COUNT); }
constexpr bool shows_values(Mode m) { return m == Mode::ALL || m == Mode::LIVE || m == Mode::NO_FLOW; }
constexpr bool shows_crosses(Mode m) { return m != Mode::PICTURE; }
constexpr bool shows_flow(Mode m) { return m == Mode::ALL || m == Mode::LIVE; }
constexpr bool hides_picture(Mode m) { return m == Mode::LIVE; }

// ---- Invented values ----

// A number that differs from the one of the step before, within 4 of `base`.
constexpr int wobble(int base, uint32_t step, int seed) { return base - 4 + int((step % 9 * 7 + uint32_t(seed) * 5) % 9); }

constexpr int chip_value(int i, uint32_t step) { return CHIPS[i].fast ? wobble(CHIPS[i].value, step, i) : CHIPS[i].value; }

constexpr int SMALL_COUNT = SMALL_COLS * SMALL_ROWS;
constexpr int SMALL_FAST = 2;  // how many small values change every second
constexpr bool small_fast(int i) { return i < SMALL_FAST; }
constexpr int small_value(int i, uint32_t step) {
  const int base = 180 + i * 37 % 400;
  return small_fast(i) ? wobble(base, step, i) : base;
}

// "38,6 °C", "1,8 kW", "62 %"; the units are C, k and %.
inline void format_value(char *out, size_t size, int value, char unit, char decimal) {
  if (unit == '%') {
    snprintf(out, size, "%d %%", value);
    return;
  }
  const int whole = (value < 0 ? -value : value) / 10, tenth = (value < 0 ? -value : value) % 10;
  snprintf(out, size, "%s%d%c%d %s", value < 0 ? "-" : "", whole, decimal, tenth, unit == 'k' ? "kW" : "°C");
}

// ---- State marks ----

enum class Mark : uint8_t { RUNNING, STOPPED, FAULT };
constexpr int MARK_EVERY = 3;  // every so many seconds one mark changes, in turn
constexpr int mark_turn(uint32_t step) { return int(step / MARK_EVERY % count_of(MARKS)); }
constexpr Mark mark_state(int i, uint32_t step) {
  constexpr uint32_t n = count_of(MARKS);
  // Turn t (from 1) moves mark t % n on: how many of the turns so far were this mark's.
  const uint32_t turns = step / MARK_EVERY, own = i ? uint32_t(i) : n;
  const uint32_t moved = turns < own ? 0 : (turns - own) / n + 1;
  return Mark((moved + uint32_t(i)) % 3);
}

// ---- Flow dashes ----

constexpr int DASH_PERIOD = 22, DASH_LENGTH = 10, DASH_STEP = 7, DASH_WIDTH = 3;
constexpr int KEEP_HOP = 24, KEEP_ARROW = 16;  // no dash in the middle of a bridge or under an arrow

constexpr int abs_of(int v) { return v < 0 ? -v : v; }
constexpr int sign_of(int v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }

constexpr bool near_any(const Pt *points, int count, int x, int y, int keep) {
  for (int i = 0; i < count; ++i)
    if (abs_of(points[i].x - x) < keep && abs_of(points[i].y - y) < keep) return true;
  return false;
}
constexpr bool near_arrow(int x, int y, int keep) {
  for (const Arrow &a : ARROWS)
    if (abs_of(a.x - x) < keep && abs_of(a.y - y) < keep) return true;
  return false;
}

// Calls `take(x, y, w, h)` in picture pixels for every dash of one straight run from `a` to `b`. `start` is how far
// along its path the run begins, so the dashes go round a corner in step. They move DASH_STEP on with each step.
template <typename F> void run_dashes(Pt a, Pt b, int start, uint32_t step, F &&take) {
  const int dx = sign_of(b.x - a.x), dy = sign_of(b.y - a.y);
  const int length = abs_of(b.x - a.x) + abs_of(b.y - a.y);
  const int phase = int(step % DASH_PERIOD) * DASH_STEP % DASH_PERIOD;
  // The first dash that may reach into the run, as a distance from its beginning.
  int at = (phase - start % DASH_PERIOD + DASH_PERIOD) % DASH_PERIOD - DASH_PERIOD;
  for (; at < length; at += DASH_PERIOD) {
    const int from = at < 0 ? 0 : at, to = at + DASH_LENGTH > length ? length : at + DASH_LENGTH;
    if (to - from < 2) continue;
    const int mx = a.x + dx * (from + to) / 2, my = a.y + dy * (from + to) / 2;
    if (near_any(HOPS, count_of(HOPS), mx, my, KEEP_HOP) || near_arrow(mx, my, KEEP_ARROW)) continue;
    const int x1 = a.x + dx * from, x2 = a.x + dx * to, y1 = a.y + dy * from, y2 = a.y + dy * to;
    if (dy == 0) take(x1 < x2 ? x1 : x2, a.y - DASH_WIDTH / 2, to - from, DASH_WIDTH);
    else take(a.x - DASH_WIDTH / 2, y1 < y2 ? y1 : y2, DASH_WIDTH, to - from);
  }
}

// Calls `take(a, b, start)` for every straight run of every path.
template <typename F> void flow_runs(F &&take) {
  for (const FlowPath &path : FLOW_PATHS) {
    int start = 0;
    for (int k = 1; k < path.count; ++k) {
      const Pt a = FLOW_POINTS[path.first + k - 1], b = FLOW_POINTS[path.first + k];
      take(a, b, start);
      start += abs_of(b.x - a.x) + abs_of(b.y - a.y);
    }
  }
}
constexpr int flow_run_count() {
  int n = 0;
  for (const FlowPath &path : FLOW_PATHS) n += path.count - 1;
  return n;
}
constexpr int fast_chip_count() {
  int n = 0;
  for (const Chip &c : CHIPS) n += c.fast;
  return n;
}

// ---- Durations ----

// What happened since the last take(), and the longest since the last reset(); in microseconds.
struct Meter {
  uint32_t longest = 0, count = 0, peak = 0;
  void add(uint32_t us) {
    if (us > longest) longest = us;
    if (us > peak) peak = us;
    ++count;
  }
  void next_second() { longest = count = 0; }
  void reset() { longest = count = peak = 0; }
};

// Ticks come once a second, but only while the tile is on the glass.
struct Presence {
  uint32_t last_ms = 0;
  // Whether the tile was off the glass since the last tick. `stall_ms` is the longest the loop stood still meanwhile:
  // a tick that is late for that reason is no absence.
  constexpr bool was_away(uint32_t now_ms, uint32_t stall_ms) const { return now_ms - last_ms > 1500 + stall_ms; }
};

// ---- Limits ----

constexpr int CHIP_LABELS = count_of(CHIPS) * 3;                             // caption, value, second line
constexpr int LABEL_COUNT = CHIP_LABELS + SMALL_COUNT + 1;                   // and the copy of the sample line
// The parts redrawn each second. LVGL keeps 32 areas; with more of them it redraws the whole glass.
constexpr int AREAS_PER_SECOND = flow_run_count() + fast_chip_count() + SMALL_FAST + 1 /* a mark */ + 1 /* the strip */;
static_assert(AREAS_PER_SECOND <= 30, "too many areas change in one second");

// The bytes LVGL takes for the tile, on the high side: a label with its text, its own font and its own colour 180,
// another object 120, an event callback 32, the place's picture object 120.
constexpr int ESTIMATED_BYTES = (LABEL_COUNT + 1) * 180 + 5 * 120 + 3 * 32 + 120;
static_assert(ESTIMATED_BYTES <= 12288, "raise `memory` of the tile in tessera-plugin.yaml");

}  // namespace hvac_picture_test
