#pragma once

// Pure C++17 parser and state evaluator for the hvac-tessera-v1 compact schematic
// wire format (see ha-hvac-drawer/docs/TESSERA.md). Zero ESPHome or LVGL dependency,
// fixed-capacity structures suitable for ESP32 without heap fragmentation.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace hvac_drawer {

// Capacities: every LVGL object of the view is made up front for these (Tessera rule 7), so they set the tile's
// `memory` price (rule 8, see estimated_view_bytes() below). Items of a schema beyond them are skipped by the parser.
static constexpr int MAX_ENTITIES = 12;
static constexpr int MAX_PIPES = 16;
static constexpr int MAX_PIPE_PTS = 8;
static constexpr int MAX_SYMBOLS = 16;
static constexpr int MAX_LABELS = 12;
static constexpr int MAX_BELLS = 4;
static constexpr int MAX_BELL_ENTITIES = 12;

enum class Look : uint8_t {
  STOPPED = 0,
  RUNNING,
  HEATING,
  COOLING,
  FAULT,
  UNAVAILABLE,
};

enum class PipeFlow : uint8_t {
  NONE = 0,
  IDLE,
  FLOWING,
  UNAVAILABLE,
};

struct PipePoint {
  uint8_t x = 0;
  uint8_t y = 0;
};

struct PipeRec {
  char med = 'n';
  PipePoint pts[MAX_PIPE_PTS];
  uint8_t pt_count = 0;
  int8_t flow_idx = -1;
};

struct SymbolRec {
  char kind[3] = {'c', 'u', '\0'};
  uint8_t x = 0;
  uint8_t y = 0;
  uint8_t rot = 0;
  int8_t entity_idx = -1;
  char act = 'n';
  int8_t alarm_idx = -1;
};

struct LabelRec {
  uint8_t x = 0;
  uint8_t y = 0;
  int8_t entity_idx = -1;
  int8_t prec = -1;
  char unit[12] = {};
};

struct BellRec {
  uint8_t x = 0;
  uint8_t y = 0;
  int8_t entity_idxs[MAX_BELL_ENTITIES];
  uint8_t count = 0;
};

struct SchemaDoc {
  bool valid = false;
  PipeRec pipes[MAX_PIPES];
  uint8_t pipe_count = 0;
  SymbolRec symbols[MAX_SYMBOLS];
  uint8_t symbol_count = 0;
  LabelRec labels[MAX_LABELS];
  uint8_t label_count = 0;
  BellRec bells[MAX_BELLS];
  uint8_t bell_count = 0;
};

struct EntityState {
  char entity_id[64] = {};
  char state[24] = {};
  char unit[12] = {};
  char device_class[20] = {};
  char hvac_action[16] = {};
  bool present = false;
};

inline int8_t parse_idx_char(const char *s, size_t len) {
  if (len == 0) return -1;
  if (len != 1) return -2;
  char c = s[0];
  if (c >= '0' && c <= '9') return static_cast<int8_t>(c - '0');
  if (c >= 'a' && c <= 'b') return static_cast<int8_t>(10 + (c - 'a'));
  return -2;
}

inline bool parse_uint8(const char *s, size_t len, uint8_t &out, uint8_t max_val = 100) {
  if (len == 0 || len > 3) return false;
  int v = 0;
  for (size_t i = 0; i < len; ++i) {
    if (s[i] < '0' || s[i] > '9') return false;
    v = v * 10 + (s[i] - '0');
  }
  if (v < 0 || v > max_val) return false;
  out = static_cast<uint8_t>(v);
  return true;
}

inline int split_fields(const char *s, size_t len, char sep, const char *ptrs[], size_t lens[], int max_parts) {
  int count = 0;
  size_t start = 0;
  for (size_t i = 0; i <= len; ++i) {
    if (i == len || s[i] == sep) {
      if (count >= max_parts) return -1;
      ptrs[count] = s + start;
      lens[count] = i - start;
      count++;
      start = i + 1;
    }
  }
  return count;
}

inline bool parse_hvac_schema(const char *input, SchemaDoc &doc) {
  doc = SchemaDoc{};
  if (!input || !*input) return false;
  size_t total_len = std::strlen(input);
  size_t pos = 0;
  bool first = true;

  while (pos <= total_len) {
    size_t end = pos;
    while (end < total_len && input[end] != ';') end++;
    size_t rlen = end - pos;
    const char *rec = input + pos;
    pos = end + 1;

    if (first) {
      first = false;
      if (rlen != 2 || rec[0] != 'v' || rec[1] != '1') return false;
      continue;
    }
    if (rlen == 0) continue;
    if (rlen < 3 || rec[1] != ':') return false;

    char tag = rec[0];
    const char *body = rec + 2;
    size_t blen = rlen - 2;
    const char *f[8];
    size_t fl[8];

    if (tag == 'P') {
      int n = split_fields(body, blen, ',', f, fl, 4);
      if (n < 2 || n > 3 || fl[0] != 1) return false;
      if (doc.pipe_count >= MAX_PIPES) continue;
      PipeRec &p = doc.pipes[doc.pipe_count];
      p.med = f[0][0];
      p.pt_count = 0;
      p.flow_idx = -1;
      const char *pp[MAX_PIPE_PTS];
      size_t ppl[MAX_PIPE_PTS];
      int pn = split_fields(f[1], fl[1], '-', pp, ppl, MAX_PIPE_PTS);
      if (pn < 2) return false;
      for (int i = 0; i < pn; ++i) {
        const char *xy[2];
        size_t xyl[2];
        if (split_fields(pp[i], ppl[i], '.', xy, xyl, 2) != 2) return false;
        uint8_t x = 0, y = 0;
        if (!parse_uint8(xy[0], xyl[0], x) || !parse_uint8(xy[1], xyl[1], y)) return false;
        p.pts[p.pt_count++] = PipePoint{x, y};
      }
      if (n == 3) {
        int8_t idx = parse_idx_char(f[2], fl[2]);
        if (idx == -2) return false;
        p.flow_idx = idx;
      }
      doc.pipe_count++;
    } else if (tag == 'S') {
      int n = split_fields(body, blen, ',', f, fl, 7);
      if (n < 4 || n > 7 || fl[0] != 2) return false;
      if (doc.symbol_count >= MAX_SYMBOLS) continue;
      SymbolRec &s = doc.symbols[doc.symbol_count];
      s.kind[0] = f[0][0];
      s.kind[1] = f[0][1];
      s.kind[2] = '\0';
      if (!parse_uint8(f[1], fl[1], s.x) || !parse_uint8(f[2], fl[2], s.y) || !parse_uint8(f[3], fl[3], s.rot, 3)) {
        return false;
      }
      s.entity_idx = -1;
      s.act = 'n';
      s.alarm_idx = -1;
      if (n >= 5) {
        int8_t idx = parse_idx_char(f[4], fl[4]);
        if (idx == -2) return false;
        s.entity_idx = idx;
      }
      if (n >= 6 && fl[5] > 0) {
        if (fl[5] != 1 || (f[5][0] != 't' && f[5][0] != 'n')) return false;
        s.act = f[5][0];
      }
      if (n >= 7) {
        int8_t aidx = parse_idx_char(f[6], fl[6]);
        if (aidx == -2) return false;
        s.alarm_idx = aidx;
      }
      doc.symbol_count++;
    } else if (tag == 'L') {
      int n = split_fields(body, blen, ',', f, fl, 5);
      if (n < 3 || n > 5) return false;
      if (doc.label_count >= MAX_LABELS) continue;
      LabelRec &l = doc.labels[doc.label_count];
      if (!parse_uint8(f[0], fl[0], l.x) || !parse_uint8(f[1], fl[1], l.y)) return false;
      int8_t idx = parse_idx_char(f[2], fl[2]);
      if (idx < 0) return false;
      l.entity_idx = idx;
      l.prec = -1;
      l.unit[0] = '\0';
      if (n >= 4 && fl[3] > 0) {
        uint8_t pr = 0;
        if (!parse_uint8(f[3], fl[3], pr, 4)) return false;
        l.prec = static_cast<int8_t>(pr);
      }
      if (n >= 5 && fl[4] > 0) {
        size_t copy = fl[4] < sizeof(l.unit) - 1 ? fl[4] : sizeof(l.unit) - 1;
        std::memcpy(l.unit, f[4], copy);
        l.unit[copy] = '\0';
      }
      doc.label_count++;
    } else if (tag == 'B') {
      int n = split_fields(body, blen, ',', f, fl, 3);
      if (n != 3) return false;
      if (doc.bell_count >= MAX_BELLS) continue;
      BellRec &b = doc.bells[doc.bell_count];
      if (!parse_uint8(f[0], fl[0], b.x) || !parse_uint8(f[1], fl[1], b.y)) return false;
      const char *bp[MAX_BELL_ENTITIES];
      size_t bpl[MAX_BELL_ENTITIES];
      int bn = split_fields(f[2], fl[2], '+', bp, bpl, MAX_BELL_ENTITIES);
      if (bn < 1) return false;
      b.count = 0;
      for (int i = 0; i < bn; ++i) {
        int8_t idx = parse_idx_char(bp[i], bpl[i]);
        if (idx < 0) return false;
        b.entity_idxs[b.count++] = idx;
      }
      doc.bell_count++;
    } else {
      return false;
    }
  }

  doc.valid = true;
  return true;
}

inline bool is_unavailable_state(const EntityState &e) {
  if (!e.present || !e.state[0]) return true;
  return std::strcmp(e.state, "unavailable") == 0 || std::strcmp(e.state, "unknown") == 0;
}

inline bool is_problem_device_class(const char *dc) {
  if (!dc || !dc[0]) return false;
  return std::strcmp(dc, "problem") == 0 || std::strcmp(dc, "safety") == 0 ||
         std::strcmp(dc, "smoke") == 0 || std::strcmp(dc, "gas") == 0 ||
         std::strcmp(dc, "moisture") == 0 || std::strcmp(dc, "heat") == 0;
}

inline bool entity_domain_is(const char *entity_id, const char *domain) {
  if (!entity_id || !domain) return false;
  size_t len = std::strlen(domain);
  return std::strncmp(entity_id, domain, len) == 0 && entity_id[len] == '.';
}

inline bool is_alarm_active(const EntityState &e) {
  if (is_unavailable_state(e)) return false;
  if (e.entity_id[0] && !entity_domain_is(e.entity_id, "binary_sensor")) return false;
  return std::strcmp(e.state, "on") == 0 && is_problem_device_class(e.device_class);
}

inline Look evaluate_symbol_look(const SymbolRec &s, const EntityState states[MAX_ENTITIES]) {
  if (s.alarm_idx >= 0 && s.alarm_idx < MAX_ENTITIES && is_alarm_active(states[s.alarm_idx])) {
    return Look::FAULT;
  }
  if (s.entity_idx < 0 || s.entity_idx >= MAX_ENTITIES) return Look::STOPPED;
  const EntityState &e = states[s.entity_idx];
  if (is_unavailable_state(e)) return Look::UNAVAILABLE;

  if (entity_domain_is(e.entity_id, "climate")) {
    if (std::strcmp(e.hvac_action, "heating") == 0) return Look::HEATING;
    if (std::strcmp(e.hvac_action, "cooling") == 0 || std::strcmp(e.hvac_action, "defrosting") == 0) {
      return Look::COOLING;
    }
    return Look::STOPPED;
  }
  if (entity_domain_is(e.entity_id, "binary_sensor")) {
    if (is_problem_device_class(e.device_class)) {
      return std::strcmp(e.state, "on") == 0 ? Look::FAULT : Look::STOPPED;
    }
    return std::strcmp(e.state, "on") == 0 ? Look::RUNNING : Look::STOPPED;
  }
  if (entity_domain_is(e.entity_id, "switch") || entity_domain_is(e.entity_id, "input_boolean") ||
      entity_domain_is(e.entity_id, "fan")) {
    return std::strcmp(e.state, "on") == 0 ? Look::RUNNING : Look::STOPPED;
  }
  if (entity_domain_is(e.entity_id, "valve")) {
    if (std::strcmp(e.state, "open") == 0 || std::strcmp(e.state, "opening") == 0) return Look::RUNNING;
    return Look::STOPPED;
  }
  if (entity_domain_is(e.entity_id, "water_heater") || entity_domain_is(e.entity_id, "sensor")) {
    return Look::STOPPED;
  }

  // Fallback when entity_id is unset (e.g. minimal fixtures): never map state=="heat"/"cool"
  // without hvac_action and never treat arbitrary positive numbers as RUNNING.
  if (e.hvac_action[0]) {
    if (std::strcmp(e.hvac_action, "heating") == 0) return Look::HEATING;
    if (std::strcmp(e.hvac_action, "cooling") == 0 || std::strcmp(e.hvac_action, "defrosting") == 0) {
      return Look::COOLING;
    }
    return Look::STOPPED;
  }
  if (is_problem_device_class(e.device_class) && std::strcmp(e.state, "on") == 0) {
    return Look::FAULT;
  }
  if (std::strcmp(e.state, "on") == 0 || std::strcmp(e.state, "open") == 0 || std::strcmp(e.state, "opening") == 0) {
    return Look::RUNNING;
  }
  return Look::STOPPED;
}

inline PipeFlow evaluate_pipe_flow(const PipeRec &p, const EntityState states[MAX_ENTITIES]) {
  if (p.flow_idx < 0 || p.flow_idx >= MAX_ENTITIES) return PipeFlow::NONE;
  const EntityState &e = states[p.flow_idx];
  if (is_unavailable_state(e)) return PipeFlow::UNAVAILABLE;
  if (std::strcmp(e.state, "on") == 0 || std::strcmp(e.state, "open") == 0 || std::strcmp(e.state, "opening") == 0) {
    return PipeFlow::FLOWING;
  }
  char *end = nullptr;
  float num = std::strtof(e.state, &end);
  if (end != e.state && *end == '\0' && std::isfinite(num) && num > 0.0f) return PipeFlow::FLOWING;
  return PipeFlow::IDLE;
}

inline uint16_t symbol_rotation_deg(uint8_t rot) {
  return static_cast<uint16_t>((rot % 4) * 90);
}

inline void symbol_box_dimensions(uint8_t rot, int base_sz, int &out_w, int &out_h) {
  int long_side = base_sz + 4;
  if ((rot % 4) == 1 || (rot % 4) == 3) {
    out_w = base_sz;
    out_h = long_side;
  } else {
    out_w = long_side;
    out_h = base_sz;
  }
}

// The translation key (translations/*.json, "screen") of a symbol's short mark (Tessera rule 10: no words in code).
inline const char *symbol_text_key(const char kind[3]) {
  static const char *const KINDS[][2] = {
      {"bo", "sym_bo"}, {"hp", "sym_hp"}, {"eh", "sym_eh"}, {"pv", "sym_pv"}, {"tk", "sym_tk"},
      {"pu", "sym_pu"}, {"v2", "sym_v2"}, {"v3", "sym_v3"}, {"ra", "sym_ra"}, {"fh", "sym_fh"},
      {"mf", "sym_mf"}, {"fn", "sym_fn"}, {"dm", "sym_dm"}, {"ch", "sym_ch"}, {"hx", "sym_hx"},
      {"fl", "sym_fl"}, {"sn", "sym_sn"}, {"ct", "sym_ct"}, {"mt", "sym_mt"},
  };
  for (const auto &k : KINDS) {
    if (std::strcmp(kind, k[0]) == 0) return k[1];
  }
  return "sym_unknown";
}

// How a pipe's medium is drawn (Tessera rule 1: a tone of the theme, never a colour number). The tone alone does not
// tell media apart (on e-paper every tone prints as ink), so return-type media (return, DHW circulation, extract air)
// are also drawn dashed, as on a paper HVAC drawing.
enum class MediumTone : uint8_t { NORMAL, ACCENT, BUSY, ALERT, GOOD };

struct MediumStyle {
  MediumTone tone = MediumTone::NORMAL;
  bool dashed = false;
  bool muted = false;  // NORMAL drawn in the muted role instead of the subtle one
};

inline MediumStyle medium_style(char med) {
  switch (med) {
    case 's': return {MediumTone::ALERT, false, false};   // supply
    case 'r': return {MediumTone::ACCENT, true, false};   // return
    case 'd': return {MediumTone::BUSY, false, false};    // dhw
    case 'c': return {MediumTone::BUSY, true, false};     // dhw circulation
    case 'w': return {MediumTone::ACCENT, false, false};  // cold water
    case 'g': return {MediumTone::BUSY, false, false};    // gas
    case 'f': return {MediumTone::GOOD, false, false};    // refrigerant
    case 'a': return {MediumTone::GOOD, false, false};    // air supply
    case 'e': return {MediumTone::NORMAL, true, true};    // air extract
    default:  return {MediumTone::NORMAL, false, false};  // generic
  }
}

// A fingerprint of the schema option (FNV-1a and length), so the view need not keep a copy of the 1280 B text to see
// whether it changed.
struct SchemaFingerprint {
  uint32_t hash = 0;
  uint32_t length = 0xFFFFFFFFu;  // never equal to a real text's
  bool operator==(const SchemaFingerprint &o) const { return hash == o.hash && length == o.length; }
  bool operator!=(const SchemaFingerprint &o) const { return !(*this == o); }
};

inline SchemaFingerprint schema_fingerprint(const char *text) {
  SchemaFingerprint fp;
  fp.hash = 2166136261u;
  fp.length = 0;
  if (!text) return fp;
  for (const char *c = text; *c; ++c) {
    fp.hash ^= static_cast<uint8_t>(*c);
    fp.hash *= 16777619u;
    fp.length++;
  }
  return fp;
}

// The tile's `memory` price (Tessera rule 8), from FIRMWARE_API.md's figures: an LVGL label about 100 B, a block about
// 80 B; a line is an object with its points pointer and count, counted as 96 B. Everything is made up front at full
// capacity, so this is the worst case and also the usual one. Pointers and LVGL points are those of the ESP32 (4 B and
// 8 B), the pure structs below have no pointers, so their sizeof is the same on the host and the chip.
static constexpr int LV_LABEL_BYTES = 100;
static constexpr int LV_BLOCK_BYTES = 80;
static constexpr int LV_LINE_BYTES = 96;
static constexpr int CHIP_POINTER_BYTES = 4;
static constexpr int CHIP_POINT_BYTES = 8;

inline constexpr int view_lvgl_bytes() {
  return LV_LABEL_BYTES                                                // status text
         + LV_BLOCK_BYTES                                              // layer
         + MAX_PIPES * 2 * LV_LINE_BYTES                               // pipe + flow mark
         + MAX_SYMBOLS * (2 * LV_BLOCK_BYTES + LV_LABEL_BYTES)         // box, direction mark, text
         + MAX_LABELS * LV_LABEL_BYTES                                 // value labels
         + MAX_BELLS * (LV_BLOCK_BYTES + LV_LABEL_BYTES);              // bell box, count
}

inline constexpr int view_member_bytes() {
  const int object_pointers = 2 + MAX_PIPES * 2 + MAX_SYMBOLS * 3 + MAX_LABELS + MAX_BELLS * 2;
  return static_cast<int>(sizeof(SchemaDoc)) + static_cast<int>(sizeof(EntityState)) * MAX_ENTITIES +
         MAX_PIPES * MAX_PIPE_PTS * CHIP_POINT_BYTES + object_pointers * CHIP_POINTER_BYTES +
         static_cast<int>(sizeof(SchemaFingerprint)) + 64;  // + the view's numbers, the plugin pointer, the tile's own
}

inline constexpr int estimated_view_bytes() { return view_lvgl_bytes() + view_member_bytes(); }

inline void format_label_text(const LabelRec &l, const EntityState &e, char *out, size_t out_sz) {
  if (is_unavailable_state(e)) {
    std::snprintf(out, out_sz, "?");
    return;
  }
  const char *unit = l.unit[0] ? l.unit : e.unit;
  char *end = nullptr;
  float num = std::strtof(e.state, &end);
  if (l.prec >= 0 && end != e.state && *end == '\0' && std::isfinite(num)) {
    if (unit[0]) std::snprintf(out, out_sz, "%.*f%s", static_cast<int>(l.prec), num, unit);
    else std::snprintf(out, out_sz, "%.*f", static_cast<int>(l.prec), num);
  } else {
    if (unit[0]) std::snprintf(out, out_sz, "%s%s", e.state, unit);
    else std::snprintf(out, out_sz, "%s", e.state);
  }
}

inline int hit_test_symbol(const SchemaDoc &doc, int tap_x, int tap_y, int width, int height, int pad, int radius_px) {
  int inner_w = width - 2 * pad;
  int inner_h = height - 2 * pad;
  if (inner_w <= 0 || inner_h <= 0) return -1;
  int best = -1;
  int best_d2 = radius_px * radius_px;
  for (int i = 0; i < doc.symbol_count; ++i) {
    const SymbolRec &s = doc.symbols[i];
    if (s.act != 't' || s.entity_idx < 0) continue;
    int sx = pad + (s.x * inner_w) / 100;
    int sy = pad + (s.y * inner_h) / 100;
    int dx = tap_x - sx;
    int dy = tap_y - sy;
    int d2 = dx * dx + dy * dy;
    if (d2 <= best_d2) {
      best_d2 = d2;
      best = i;
    }
  }
  return best;
}

}  // namespace hvac_drawer
