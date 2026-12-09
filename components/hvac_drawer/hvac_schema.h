#pragma once

// Pure C++17 parser and state evaluator for the hvac-tessera-v2 compact schematic wire
// format (spec: ha-hvac-drawer docs/TESSERA.md, section 4; reference parser:
// edParseTessera() in ha-hvac-drawer src/editor/tessera.js). Zero ESPHome or LVGL
// dependency, fixed-capacity structures suitable for ESP32 without heap fragmentation.
//
// The error codes (parse_error_code()) are the same strings as the reference parser,
// except "legacy_v1": the old hvac-tessera-v1 format is no longer drawn (it carries no
// aspect ratio and could never reach the screen through a 64-character text option).

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace hvac_drawer {

// Capacities of the wire format (docs/TESSERA.md 4.3, the card's exporter keeps to them). Every LVGL object of the
// view is made up front for them (Tessera rule 7), so they also set the tile's `memory` price (rule 8,
// estimated_view_bytes() below).
static constexpr int MAX_ENTITIES = 12;
static constexpr int MAX_PIPES = 24;
static constexpr int MAX_PIPE_PTS = 8;
static constexpr int MAX_SYMBOLS = 24;
static constexpr int MAX_LABELS = 16;
static constexpr int MAX_BELLS = 6;
static constexpr int MAX_BELL_ENTITIES = 12;

// Wire format limits (docs/TESSERA.md 4.1-4.4).
static constexpr int CHUNK_CHARS = 64;                             // code points per list item
static constexpr int MAX_CHUNKS = 16;                              // items of the schema list
static constexpr int MAX_SCHEMA_CHARS = CHUNK_CHARS * MAX_CHUNKS;  // 1024 code points
static constexpr int COORD_MAX = 1295;                             // "zz" in base 36
static constexpr int RATIO_MAX = 9999;
static constexpr int MAX_UNIT_CHARS = 6;
static constexpr int UNIT_BYTES = MAX_UNIT_CHARS * 4 + 1;  // 6 UTF-8 code points + NUL
// Joined schema buffer. The whole options JSON is at most 1280 bytes, so a joined
// schema from Tessera always fits; a longer one is reported as too_big.
static constexpr size_t SCHEMA_BUF_BYTES = 1280;

enum class ParseError : uint8_t {
  OK = 0,
  EMPTY,
  BAD_CHUNK,
  CHUNK_TOO_LONG,
  TOO_MANY_CHUNKS,
  DUPLICATE_CHUNK,
  TOO_BIG,
  BAD_VERSION,
  LEGACY_V1,
  BAD_RATIO,
  UNKNOWN_RECORD,
  BAD_PIPE,
  BAD_PIPE_PTS,
  BAD_SYMBOL,
  BAD_ACT,
  BAD_FLAG,
  BAD_LABEL,
  BAD_BELL,
  TOO_MANY_PIPES,
  TOO_MANY_SYMBOLS,
  TOO_MANY_LABELS,
  TOO_MANY_BELLS,
};

inline const char *parse_error_code(ParseError e) {
  switch (e) {
    case ParseError::OK: return "ok";
    case ParseError::EMPTY: return "empty";
    case ParseError::BAD_CHUNK: return "bad_chunk";
    case ParseError::CHUNK_TOO_LONG: return "chunk_too_long";
    case ParseError::TOO_MANY_CHUNKS: return "too_many_chunks";
    case ParseError::DUPLICATE_CHUNK: return "duplicate_chunk";
    case ParseError::TOO_BIG: return "too_big";
    case ParseError::BAD_VERSION: return "bad_version";
    case ParseError::LEGACY_V1: return "legacy_v1";
    case ParseError::BAD_RATIO: return "bad_ratio";
    case ParseError::UNKNOWN_RECORD: return "unknown_record";
    case ParseError::BAD_PIPE: return "bad_pipe";
    case ParseError::BAD_PIPE_PTS: return "bad_pipe_pts";
    case ParseError::BAD_SYMBOL: return "bad_symbol";
    case ParseError::BAD_ACT: return "bad_act";
    case ParseError::BAD_FLAG: return "bad_flag";
    case ParseError::BAD_LABEL: return "bad_label";
    case ParseError::BAD_BELL: return "bad_bell";
    case ParseError::TOO_MANY_PIPES: return "too_many_pipes";
    case ParseError::TOO_MANY_SYMBOLS: return "too_many_symbols";
    case ParseError::TOO_MANY_LABELS: return "too_many_labels";
    case ParseError::TOO_MANY_BELLS: return "too_many_bells";
  }
  return "unknown";
}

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

// All coordinates are raw wire values 0..COORD_MAX per axis.
struct PipePoint {
  uint16_t x = 0;
  uint16_t y = 0;
};

struct PipeRec {
  char med = 'n';
  PipePoint pts[MAX_PIPE_PTS];
  uint8_t pt_count = 0;
  int8_t flow_idx = -1;
};

struct SymbolRec {
  char kind[3] = {'c', 'u', '\0'};
  uint16_t x = 0;
  uint16_t y = 0;
  uint8_t rot = 0;
  int8_t entity_idx = -1;
  char act = 'n';
  int8_t alarm_idx = -1;
  bool alarm_unavail = false;  // "u": alarm entity unavailable/unknown also alarms
};

struct LabelRec {
  uint16_t x = 0;
  uint16_t y = 0;
  int8_t entity_idx = -1;
  int8_t prec = -1;
  char unit[UNIT_BYTES] = {};
};

struct BellRec {
  uint16_t x = 0;
  uint16_t y = 0;
  int8_t entity_idxs[MAX_BELL_ENTITIES] = {};
  uint8_t count = 0;
  bool unavail = false;  // ",u": any entity unavailable/unknown also alarms
};

struct SchemaDoc {
  bool valid = false;
  ParseError error = ParseError::EMPTY;
  uint16_t ratio = 100;  // drawing width * 100 / height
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

// ---- Low-level helpers -------------------------------------------------------------

// Number of UTF-8 code points (continuation bytes are not counted).
inline size_t utf8_char_count(const char *s, size_t len) {
  size_t n = 0;
  for (size_t i = 0; i < len; ++i) {
    if ((static_cast<unsigned char>(s[i]) & 0xC0u) != 0x80u) ++n;
  }
  return n;
}

// One lowercase base-36 digit ("0"-"9", "a"-"z") -> 0..35, otherwise -1.
inline int c36_digit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'z') return 10 + (c - 'a');
  return -1;
}

// Entity index digit ("0"-"9", "a", "b") -> 0..11, otherwise -1.
inline int idx_digit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c == 'a' || c == 'b') return 10 + (c - 'a');
  return -1;
}

// Four base-36 characters "xxyy" -> x, y (0..1295).
inline bool parse_xy(const char *p, uint16_t &x, uint16_t &y) {
  int d[4];
  for (int i = 0; i < 4; ++i) {
    d[i] = c36_digit(p[i]);
    if (d[i] < 0) return false;
  }
  x = static_cast<uint16_t>(d[0] * 36 + d[1]);
  y = static_cast<uint16_t>(d[2] * 36 + d[3]);
  return true;
}

// Split s[0..len) at sep into at most max_parts fields; returns -1 if there are more.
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

// Optional single-character index field: "" -> -1 (ok), valid digit -> 0..11, else false.
inline bool parse_opt_idx(const char *s, size_t len, int8_t &out) {
  if (len == 0) {
    out = -1;
    return true;
  }
  if (len != 1) return false;
  int v = idx_digit(s[0]);
  if (v < 0) return false;
  out = static_cast<int8_t>(v);
  return true;
}

// ---- Chunk list -> joined schema (docs/TESSERA.md 4.2) ----------------------------------

// Joins the schema list items in order, without separator, into out (NUL-terminated).
// chunks[i] == nullptr stands for a non-text item. When count > MAX_CHUNKS nothing of
// chunks is read (too_many_chunks), so the caller may pass the real item count.
// Two identical items are duplicate_chunk: Tessera drops a list that holds a value twice,
// so the exporter guarantees pairwise different items; this reports a violation.
inline ParseError join_schema_chunks(const char *const chunks[], int count, char *out, size_t out_sz) {
  if (!out || out_sz == 0) return ParseError::TOO_BIG;
  out[0] = '\0';
  if (count > MAX_CHUNKS) return ParseError::TOO_MANY_CHUNKS;
  for (int i = 0; i < count; ++i) {
    const char *c = chunks[i];
    if (!c || !c[0]) return ParseError::BAD_CHUNK;
    if (utf8_char_count(c, std::strlen(c)) > static_cast<size_t>(CHUNK_CHARS)) return ParseError::CHUNK_TOO_LONG;
  }
  for (int i = 1; i < count; ++i) {
    for (int j = 0; j < i; ++j) {
      if (std::strcmp(chunks[i], chunks[j]) == 0) return ParseError::DUPLICATE_CHUNK;
    }
  }
  size_t len = 0;
  for (int i = 0; i < count; ++i) {
    size_t n = std::strlen(chunks[i]);
    if (len + n >= out_sz) {
      out[0] = '\0';
      return ParseError::TOO_BIG;
    }
    std::memcpy(out + len, chunks[i], n);
    len += n;
  }
  out[len] = '\0';
  return len == 0 ? ParseError::EMPTY : ParseError::OK;
}

// ---- Record parsers (docs/TESSERA.md 4.3) -----------------------------------------------

// "r=<n>", n = 1..9999 without leading zero.
inline bool parse_ratio(const char *r, size_t rl, uint16_t &out) {
  if (rl < 3 || rl > 6 || r[0] != 'r' || r[1] != '=' || r[2] < '1' || r[2] > '9') return false;
  int v = 0;
  for (size_t i = 2; i < rl; ++i) {
    if (r[i] < '0' || r[i] > '9') return false;
    v = v * 10 + (r[i] - '0');
  }
  if (v < 1 || v > RATIO_MAX) return false;
  out = static_cast<uint16_t>(v);
  return true;
}

// P<med><xxyy>{2..8}[,<idx>]
inline ParseError parse_pipe_rec(const char *r, size_t rl, PipeRec &p) {
  if (rl < 2 || r[1] < 'a' || r[1] > 'z') return ParseError::BAD_PIPE;
  size_t comma = rl;
  for (size_t i = 2; i < rl; ++i) {
    if (r[i] == ',') {
      comma = i;
      break;
    }
  }
  size_t pts_len = comma - 2;
  if (pts_len == 0 || pts_len % 4 != 0) return ParseError::BAD_PIPE;
  for (size_t i = 2; i < comma; ++i) {
    if (c36_digit(r[i]) < 0) return ParseError::BAD_PIPE;
  }
  int8_t flow = -1;
  if (comma < rl) {
    // Exactly one index character after the comma (a second comma fails here too).
    if (rl - comma != 2 || idx_digit(r[comma + 1]) < 0) return ParseError::BAD_PIPE;
    flow = static_cast<int8_t>(idx_digit(r[comma + 1]));
  }
  size_t n = pts_len / 4;
  if (n < 2 || n > static_cast<size_t>(MAX_PIPE_PTS)) return ParseError::BAD_PIPE_PTS;
  p = PipeRec{};
  p.med = r[1];
  for (size_t k = 0; k < n; ++k) {
    parse_xy(r + 2 + k * 4, p.pts[k].x, p.pts[k].y);
  }
  p.pt_count = static_cast<uint8_t>(n);
  p.flow_idx = flow;
  return ParseError::OK;
}

// S<kind><xxyy><rot>[,[eIdx][,[act][,[alarmIdx][,[u]]]]]
inline ParseError parse_symbol_rec(const char *r, size_t rl, SymbolRec &s) {
  if (rl < 8) return ParseError::BAD_SYMBOL;
  bool kind_ok = (c36_digit(r[1]) >= 0) && (c36_digit(r[2]) >= 0);
  uint16_t x = 0, y = 0;
  if (!kind_ok || !parse_xy(r + 3, x, y) || r[7] < '0' || r[7] > '3') return ParseError::BAD_SYMBOL;
  int8_t e_idx = -1;
  char act = 'n';
  int8_t a_idx = -1;
  bool unavail = false;
  if (rl > 8) {
    if (r[8] != ',') return ParseError::BAD_SYMBOL;
    const char *f[4];
    size_t fl[4];
    int n = split_fields(r + 9, rl - 9, ',', f, fl, 4);
    if (n < 1) return ParseError::BAD_SYMBOL;
    if (!parse_opt_idx(f[0], fl[0], e_idx)) return ParseError::BAD_SYMBOL;
    if (n >= 2 && fl[1] > 0) {
      if (fl[1] != 1 || (f[1][0] != 't' && f[1][0] != 'n')) return ParseError::BAD_SYMBOL;
      act = f[1][0];
    }
    if (n >= 3 && !parse_opt_idx(f[2], fl[2], a_idx)) return ParseError::BAD_SYMBOL;
    if (n >= 4 && fl[3] > 0) {
      if (fl[3] != 1 || f[3][0] != 'u') return ParseError::BAD_SYMBOL;
      unavail = true;
    }
  }
  if (act == 't' && e_idx < 0) return ParseError::BAD_ACT;
  if (unavail && a_idx < 0) return ParseError::BAD_FLAG;
  s = SymbolRec{};
  s.kind[0] = r[1];
  s.kind[1] = r[2];
  s.kind[2] = '\0';
  s.x = x;
  s.y = y;
  s.rot = static_cast<uint8_t>(r[7] - '0');
  s.entity_idx = e_idx;
  s.act = act;
  s.alarm_idx = a_idx;
  s.alarm_unavail = unavail;
  return ParseError::OK;
}

// L<xxyy><eIdx>[,[prec][,unit]]
inline ParseError parse_label_rec(const char *r, size_t rl, LabelRec &l) {
  if (rl < 6) return ParseError::BAD_LABEL;
  uint16_t x = 0, y = 0;
  if (!parse_xy(r + 1, x, y) || idx_digit(r[5]) < 0) return ParseError::BAD_LABEL;
  int8_t prec = -1;
  const char *unit = "";
  size_t unit_len = 0;
  if (rl > 6) {
    if (r[6] != ',') return ParseError::BAD_LABEL;
    const char *f[2];
    size_t fl[2];
    int n = split_fields(r + 7, rl - 7, ',', f, fl, 2);
    if (n < 1) return ParseError::BAD_LABEL;
    if (fl[0] > 0) {
      if (fl[0] != 1 || f[0][0] < '0' || f[0][0] > '4') return ParseError::BAD_LABEL;
      prec = static_cast<int8_t>(f[0][0] - '0');
    }
    if (n == 2) {
      unit = f[1];
      unit_len = fl[1];
      if (utf8_char_count(unit, unit_len) > static_cast<size_t>(MAX_UNIT_CHARS) ||
          unit_len >= static_cast<size_t>(UNIT_BYTES)) {
        return ParseError::BAD_LABEL;
      }
    }
  }
  l = LabelRec{};
  l.x = x;
  l.y = y;
  l.entity_idx = static_cast<int8_t>(idx_digit(r[5]));
  l.prec = prec;
  std::memcpy(l.unit, unit, unit_len);
  l.unit[unit_len] = '\0';
  return ParseError::OK;
}

// B<xxyy><idx>{1..12}[,u]
inline ParseError parse_bell_rec(const char *r, size_t rl, BellRec &b) {
  if (rl < 6) return ParseError::BAD_BELL;
  uint16_t x = 0, y = 0;
  if (!parse_xy(r + 1, x, y)) return ParseError::BAD_BELL;
  size_t i = 5;
  int8_t idxs[MAX_BELL_ENTITIES] = {};
  int count = 0;
  while (i < rl && r[i] != ',') {
    int v = idx_digit(r[i]);
    if (v < 0 || count >= MAX_BELL_ENTITIES) return ParseError::BAD_BELL;
    idxs[count++] = static_cast<int8_t>(v);
    ++i;
  }
  if (count == 0) return ParseError::BAD_BELL;
  bool unavail = false;
  if (i < rl) {
    if (rl - i != 2 || r[i + 1] != 'u') return ParseError::BAD_BELL;
    unavail = true;
  }
  b = BellRec{};
  b.x = x;
  b.y = y;
  for (int k = 0; k < count; ++k) b.entity_idxs[k] = idxs[k];
  b.count = static_cast<uint8_t>(count);
  b.unavail = unavail;
  return ParseError::OK;
}

inline ParseError parse_v2_body(const char *s, size_t len, SchemaDoc &doc) {
  if (utf8_char_count(s, len) > static_cast<size_t>(MAX_SCHEMA_CHARS)) return ParseError::TOO_BIG;
  size_t pos = 0;
  int rec_no = 0;
  while (pos <= len) {
    size_t end = pos;
    while (end < len && s[end] != ';') ++end;
    const char *r = s + pos;
    size_t rl = end - pos;
    pos = end + 1;

    if (rec_no == 0) {  // "v2", checked by the caller
      rec_no = 1;
      continue;
    }
    if (rec_no == 1) {
      rec_no = 2;
      if (!parse_ratio(r, rl, doc.ratio)) return ParseError::BAD_RATIO;
      continue;
    }
    if (rl == 0) continue;

    ParseError err = ParseError::OK;
    switch (r[0]) {
      case 'P': {
        PipeRec p;
        err = parse_pipe_rec(r, rl, p);
        if (err != ParseError::OK) return err;
        if (doc.pipe_count >= MAX_PIPES) return ParseError::TOO_MANY_PIPES;
        doc.pipes[doc.pipe_count++] = p;
        break;
      }
      case 'S': {
        SymbolRec sym;
        err = parse_symbol_rec(r, rl, sym);
        if (err != ParseError::OK) return err;
        if (doc.symbol_count >= MAX_SYMBOLS) return ParseError::TOO_MANY_SYMBOLS;
        doc.symbols[doc.symbol_count++] = sym;
        break;
      }
      case 'L': {
        LabelRec lab;
        err = parse_label_rec(r, rl, lab);
        if (err != ParseError::OK) return err;
        if (doc.label_count >= MAX_LABELS) return ParseError::TOO_MANY_LABELS;
        doc.labels[doc.label_count++] = lab;
        break;
      }
      case 'B': {
        BellRec bell;
        err = parse_bell_rec(r, rl, bell);
        if (err != ParseError::OK) return err;
        if (doc.bell_count >= MAX_BELLS) return ParseError::TOO_MANY_BELLS;
        doc.bells[doc.bell_count++] = bell;
        break;
      }
      default:
        return ParseError::UNKNOWN_RECORD;
    }
  }
  if (rec_no < 2) return ParseError::BAD_RATIO;
  return ParseError::OK;
}

// Parses a joined schema string. On error doc holds no elements (valid == false) and
// doc.error says why; nothing must be drawn then.
inline ParseError parse_schema(const char *input, SchemaDoc &doc) {
  doc = SchemaDoc{};
  ParseError err = ParseError::EMPTY;
  if (input && input[0]) {
    size_t len = std::strlen(input);
    bool v1 = len >= 2 && input[0] == 'v' && input[1] == '1' && (len == 2 || input[2] == ';');
    bool v2 = len >= 2 && input[0] == 'v' && input[1] == '2' && (len == 2 || input[2] == ';');
    if (v2) err = parse_v2_body(input, len, doc);
    else if (v1) err = ParseError::LEGACY_V1;
    else err = ParseError::BAD_VERSION;
  }
  if (err != ParseError::OK) {
    doc = SchemaDoc{};
    doc.error = err;
    return err;
  }
  doc.valid = true;
  doc.error = ParseError::OK;
  return err;
}

// The plugin's normal path: join the list items (buf = scratch, SCHEMA_BUF_BYTES), then parse.
inline ParseError parse_schema_chunks(const char *const chunks[], int count, char *buf, size_t buf_sz,
                                      SchemaDoc &doc) {
  ParseError err = join_schema_chunks(chunks, count, buf, buf_sz);
  if (err != ParseError::OK) {
    doc = SchemaDoc{};
    doc.error = err;
    return err;
  }
  return parse_schema(buf, doc);
}

// ---- Uniform, centred scaling (docs/TESSERA.md 4.4, issue #4) ---------------------------

// Drawing frame inside the padded area: dw / dh == ratio / 100 (rounded to whole
// pixels), letterboxed and centred. Every element and the hit-test use map_x()/map_y().
struct Viewport {
  int ox = 0;
  int oy = 0;
  int dw = 0;
  int dh = 0;
};

inline Viewport fit_viewport(int ratio, int width, int height, int pad) {
  Viewport vp;
  int iw = width - 2 * pad;
  int ih = height - 2 * pad;
  if (iw <= 0 || ih <= 0 || ratio <= 0) return vp;
  long long iw_l = iw, ih_l = ih, r_l = ratio;
  if (iw_l * 100 <= ih_l * r_l) {
    // The drawing is relatively wider than the area: full width, height from the ratio.
    vp.dw = iw;
    vp.dh = static_cast<int>((iw_l * 100 + r_l / 2) / r_l);
  } else {
    vp.dh = ih;
    vp.dw = static_cast<int>((ih_l * r_l + 50) / 100);
  }
  if (vp.dw > iw) vp.dw = iw;
  if (vp.dh > ih) vp.dh = ih;
  if (vp.dw < 1) vp.dw = 1;
  if (vp.dh < 1) vp.dh = 1;
  vp.ox = pad + (iw - vp.dw) / 2;
  vp.oy = pad + (ih - vp.dh) / 2;
  return vp;
}

inline int map_x(const Viewport &vp, int v) {
  return vp.ox + static_cast<int>((static_cast<long long>(v) * vp.dw + COORD_MAX / 2) / COORD_MAX);
}

inline int map_y(const Viewport &vp, int v) {
  return vp.oy + static_cast<int>((static_cast<long long>(v) * vp.dh + COORD_MAX / 2) / COORD_MAX);
}

// Symbol box side: 9 % of the shorter frame side (as the card's preview), clamped to
// [min_px, max_px]; min_px wins if the two cross (touch target minimum).
inline int symbol_size_px(const Viewport &vp, int min_px, int max_px) {
  int shorter = vp.dw < vp.dh ? vp.dw : vp.dh;
  int s = shorter * 9 / 100;
  if (s > max_px) s = max_px;
  if (s < min_px) s = min_px;
  return s;
}

// ---- State evaluation -----------------------------------------------------------------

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

// "u" flag: a configured alarm entity that is unavailable/unknown (or has no state at
// all) alarms. An empty slot (no entity chosen in Tessera) never alarms.
inline bool is_alarm_unavailable(const EntityState &e) {
  return e.entity_id[0] != '\0' && is_unavailable_state(e);
}

inline bool symbol_alarm_active(const SymbolRec &s, const EntityState states[MAX_ENTITIES]) {
  if (s.alarm_idx < 0 || s.alarm_idx >= MAX_ENTITIES) return false;
  const EntityState &a = states[s.alarm_idx];
  return is_alarm_active(a) || (s.alarm_unavail && is_alarm_unavailable(a));
}

inline int bell_active_count(const BellRec &b, const EntityState states[MAX_ENTITIES]) {
  int active = 0;
  for (int k = 0; k < b.count; ++k) {
    int8_t idx = b.entity_idxs[k];
    if (idx < 0 || idx >= MAX_ENTITIES) continue;
    const EntityState &e = states[idx];
    if (is_alarm_active(e) || (b.unavail && is_alarm_unavailable(e))) active++;
  }
  return active;
}

inline Look evaluate_symbol_look(const SymbolRec &s, const EntityState states[MAX_ENTITIES]) {
  if (symbol_alarm_active(s, states)) return Look::FAULT;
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

// ---- The tile's memory price (Tessera rule 8, issue #3) ---------------------------------

// Every LVGL object of the view is made up front for the wire capacities (MAX_*, docs/TESSERA.md 4.3, the same as the
// card's exporter), so the full capacity is the worst case and also the usual one. FIRMWARE_API.md's figures: an LVGL
// label about 100 B, a block about 80 B; a line is an object with its points pointer and count, counted as 96 B.
static constexpr int LV_LABEL_BYTES = 100;
static constexpr int LV_BLOCK_BYTES = 80;
static constexpr int LV_LINE_BYTES = 96;
// The ESP32's lv_point_precise_t (two int32_t, LV_USE_FLOAT off) and pointer.
static constexpr int CHIP_POINT_BYTES = 8;
static constexpr int CHIP_POINTER_BYTES = 4;

// The view's LVGL objects: one line per pipe (its flow is told by its width and opacity, not by a second line), a
// block per symbol (its direction mark is a side of its border, not an object) with its text, a value label per label,
// a block and a count per bell, the status text and the layer.
inline constexpr int view_lvgl_bytes() {
  return LV_LABEL_BYTES                                         // status text
         + LV_BLOCK_BYTES                                       // layer
         + MAX_PIPES * LV_LINE_BYTES                            // pipe
         + MAX_SYMBOLS * (LV_BLOCK_BYTES + LV_LABEL_BYTES)      // box, text
         + MAX_LABELS * LV_LABEL_BYTES                          // value labels
         + MAX_BELLS * (LV_BLOCK_BYTES + LV_LABEL_BYTES);       // bell box, count
}

// What the view keeps besides its objects: the parsed schema, the entity states, the pipes' points, a pointer per
// object and 64 B for its numbers. The schema's 1280 B join buffer is not kept: it lives only while parsing. The pure
// structs have no pointers, so their sizeof is the same on the host and the chip; the view's own sizeof on the chip is
// held to this figure by a static_assert in hvac_drawer.cpp.
inline constexpr int view_object_count() { return 2 + MAX_PIPES + MAX_SYMBOLS * 2 + MAX_LABELS + MAX_BELLS * 2; }

inline constexpr int view_member_bytes() {
  return static_cast<int>(sizeof(SchemaDoc)) + static_cast<int>(sizeof(EntityState)) * MAX_ENTITIES +
         MAX_PIPES * MAX_PIPE_PTS * CHIP_POINT_BYTES + view_object_count() * CHIP_POINTER_BYTES + 64;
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

// Nearest interactive (toggle) symbol whose drawn box (symbol_box_dimensions() around the
// mapped centre, same uniform mapping as the drawing, issue #4), grown by slop_px on every
// side, contains the tap; -1 if none. Overlaps go to the nearest centre.
inline int hit_test_symbol(const SchemaDoc &doc, const Viewport &vp, int tap_x, int tap_y, int sym_sz, int slop_px) {
  if (!doc.valid || vp.dw <= 0 || vp.dh <= 0) return -1;
  int best = -1;
  long long best_d2 = 0;
  for (int i = 0; i < doc.symbol_count; ++i) {
    const SymbolRec &s = doc.symbols[i];
    if (s.act != 't' || s.entity_idx < 0) continue;
    int box_w = sym_sz;
    int box_h = sym_sz;
    symbol_box_dimensions(s.rot, sym_sz, box_w, box_h);
    long long dx = tap_x - map_x(vp, s.x);
    long long dy = tap_y - map_y(vp, s.y);
    long long ax = dx < 0 ? -dx : dx;
    long long ay = dy < 0 ? -dy : dy;
    if (ax > box_w / 2 + slop_px || ay > box_h / 2 + slop_px) continue;
    long long d2 = dx * dx + dy * dy;
    if (best < 0 || d2 < best_d2) {
      best_d2 = d2;
      best = i;
    }
  }
  return best;
}

}  // namespace hvac_drawer
