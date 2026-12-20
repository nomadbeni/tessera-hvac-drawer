#pragma once

// Pure C++17 parser and state evaluator for the hvac-tessera-v3 compact schematic wire
// format, and the legacy v2 (spec: ha-hvac-drawer docs/TESSERA.md, sections 4 and 7; reference parser:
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
static constexpr int MAX_ENTITIES = 18;
static constexpr int V2_MAX_ENTITIES = 12;  // the legacy v2 carries e1..e12 (index "0"-"b")
static constexpr int MAX_PIPES = 24;
static constexpr int MAX_PIPE_PTS = 8;
static constexpr int MAX_SYMBOLS = 24;
static constexpr int MAX_LABELS = 16;
static constexpr int MAX_BELLS = 6;
static constexpr int MAX_BELL_ENTITIES = 18;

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
  // v3: the symbol's on-canvas size after rotation, normalized per axis like x and y (1..COORD_MAX); 0 in a v2 schema,
  // which is drawn at the nominal size (symbol_box_px()).
  uint16_t w = 0;
  uint16_t h = 0;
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
  uint8_t version = 0;  // 2 or 3 once parsed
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
  int8_t position = -1;  // a valve's or damper's current_position attribute, 0..100; -1 when it has none (issue #6)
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

// Entity index digit -> 0..n-1, otherwise -1: v3 "0"-"9", "a"-"h" (n = 18), v2 "0"-"9", "a", "b" (n = 12).
inline int idx_digit(char c, int n = MAX_ENTITIES) {
  int v = -1;
  if (c >= '0' && c <= '9') v = c - '0';
  else if (c >= 'a' && c <= 'z') v = 10 + (c - 'a');
  return v >= 0 && v < n ? v : -1;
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

// Optional single-character index field: "" -> -1 (ok), valid digit -> 0..n-1, else false.
inline bool parse_opt_idx(const char *s, size_t len, int8_t &out, int n) {
  if (len == 0) {
    out = -1;
    return true;
  }
  if (len != 1) return false;
  int v = idx_digit(s[0], n);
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

// P<med><xxyy>{2..8}[,<idx>]; n = the version's entity count (MAX_ENTITIES, V2_MAX_ENTITIES).
inline ParseError parse_pipe_rec(const char *r, size_t rl, PipeRec &p, int n_idx = MAX_ENTITIES) {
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
    if (rl - comma != 2 || idx_digit(r[comma + 1], n_idx) < 0) return ParseError::BAD_PIPE;
    flow = static_cast<int8_t>(idx_digit(r[comma + 1], n_idx));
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

// v3: S<kind><xxyy><rot><wwhh>[,[eIdx][,[act][,[alarmIdx][,[u]]]]]; v2 (sized = false): no <wwhh>.
inline ParseError parse_symbol_rec(const char *r, size_t rl, SymbolRec &s, bool sized = true,
                                   int n_idx = MAX_ENTITIES) {
  const size_t head = sized ? 12 : 8;
  if (rl < head) return ParseError::BAD_SYMBOL;
  bool kind_ok = (c36_digit(r[1]) >= 0) && (c36_digit(r[2]) >= 0);
  uint16_t x = 0, y = 0;
  if (!kind_ok || !parse_xy(r + 3, x, y) || r[7] < '0' || r[7] > '3') return ParseError::BAD_SYMBOL;
  uint16_t w = 0, h = 0;
  if (sized && (!parse_xy(r + 8, w, h) || w == 0 || h == 0)) return ParseError::BAD_SYMBOL;
  int8_t e_idx = -1;
  char act = 'n';
  int8_t a_idx = -1;
  bool unavail = false;
  if (rl > head) {
    if (r[head] != ',') return ParseError::BAD_SYMBOL;
    const char *f[4];
    size_t fl[4];
    int n = split_fields(r + head + 1, rl - head - 1, ',', f, fl, 4);
    if (n < 1) return ParseError::BAD_SYMBOL;
    if (!parse_opt_idx(f[0], fl[0], e_idx, n_idx)) return ParseError::BAD_SYMBOL;
    if (n >= 2 && fl[1] > 0) {
      if (fl[1] != 1 || (f[1][0] != 't' && f[1][0] != 'n')) return ParseError::BAD_SYMBOL;
      act = f[1][0];
    }
    if (n >= 3 && !parse_opt_idx(f[2], fl[2], a_idx, n_idx)) return ParseError::BAD_SYMBOL;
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
  s.w = w;
  s.h = h;
  s.entity_idx = e_idx;
  s.act = act;
  s.alarm_idx = a_idx;
  s.alarm_unavail = unavail;
  return ParseError::OK;
}

// L<xxyy><eIdx>[,[prec][,unit]]
inline ParseError parse_label_rec(const char *r, size_t rl, LabelRec &l, int n_idx = MAX_ENTITIES) {
  if (rl < 6) return ParseError::BAD_LABEL;
  uint16_t x = 0, y = 0;
  if (!parse_xy(r + 1, x, y) || idx_digit(r[5], n_idx) < 0) return ParseError::BAD_LABEL;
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
  l.entity_idx = static_cast<int8_t>(idx_digit(r[5], n_idx));
  l.prec = prec;
  std::memcpy(l.unit, unit, unit_len);
  l.unit[unit_len] = '\0';
  return ParseError::OK;
}

// B<xxyy><idx>{1..n}[,u]: v3 n = 18, v2 n = 12.
inline ParseError parse_bell_rec(const char *r, size_t rl, BellRec &b, int n_idx = MAX_ENTITIES) {
  if (rl < 6) return ParseError::BAD_BELL;
  uint16_t x = 0, y = 0;
  if (!parse_xy(r + 1, x, y)) return ParseError::BAD_BELL;
  size_t i = 5;
  int8_t idxs[MAX_BELL_ENTITIES] = {};
  int count = 0;
  while (i < rl && r[i] != ',') {
    int v = idx_digit(r[i], n_idx);
    if (v < 0 || count >= n_idx || count >= MAX_BELL_ENTITIES) return ParseError::BAD_BELL;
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

// The body of a v3 (version 3) or v2 (version 2) schema: the same records, but v2 symbols carry no size and its
// entity indices stop at "b".
inline ParseError parse_body(const char *s, size_t len, SchemaDoc &doc, int version) {
  if (utf8_char_count(s, len) > static_cast<size_t>(MAX_SCHEMA_CHARS)) return ParseError::TOO_BIG;
  const bool sized = version >= 3;
  const int n_idx = version >= 3 ? MAX_ENTITIES : V2_MAX_ENTITIES;
  size_t pos = 0;
  int rec_no = 0;
  while (pos <= len) {
    size_t end = pos;
    while (end < len && s[end] != ';') ++end;
    const char *r = s + pos;
    size_t rl = end - pos;
    pos = end + 1;

    if (rec_no == 0) {  // "v3" / "v2", checked by the caller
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
        err = parse_pipe_rec(r, rl, p, n_idx);
        if (err != ParseError::OK) return err;
        if (doc.pipe_count >= MAX_PIPES) return ParseError::TOO_MANY_PIPES;
        doc.pipes[doc.pipe_count++] = p;
        break;
      }
      case 'S': {
        SymbolRec sym;
        err = parse_symbol_rec(r, rl, sym, sized, n_idx);
        if (err != ParseError::OK) return err;
        if (doc.symbol_count >= MAX_SYMBOLS) return ParseError::TOO_MANY_SYMBOLS;
        doc.symbols[doc.symbol_count++] = sym;
        break;
      }
      case 'L': {
        LabelRec lab;
        err = parse_label_rec(r, rl, lab, n_idx);
        if (err != ParseError::OK) return err;
        if (doc.label_count >= MAX_LABELS) return ParseError::TOO_MANY_LABELS;
        doc.labels[doc.label_count++] = lab;
        break;
      }
      case 'B': {
        BellRec bell;
        err = parse_bell_rec(r, rl, bell, n_idx);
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
    bool v3 = len >= 2 && input[0] == 'v' && input[1] == '3' && (len == 2 || input[2] == ';');
    if (v3 || v2) {
      err = parse_body(input, len, doc, v3 ? 3 : 2);
      if (err == ParseError::OK) doc.version = v3 ? 3 : 2;
    }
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

// A symbol's drawn box in pixels. v3: its own size from the schema (w', h' mapped like the coordinates, so the pipes
// meet its edge), enlarged in proportion while its shorter side is below min_px (a tiny symbol stays readable, a
// tappable one keeps a touch-sized key; the enlarged block covers the pipe ends under it). v2 (no size): the nominal
// box of side nominal_px (symbol_box_dimensions()).
inline void symbol_box_px(const SymbolRec &s, int dw, int dh, int nominal_px, int min_px, int &out_w, int &out_h) {
  if (s.w == 0 || s.h == 0 || dw <= 0 || dh <= 0) {
    symbol_box_dimensions(s.rot, nominal_px, out_w, out_h);
    return;
  }
  long long w = (static_cast<long long>(s.w) * dw + COORD_MAX / 2) / COORD_MAX;
  long long h = (static_cast<long long>(s.h) * dh + COORD_MAX / 2) / COORD_MAX;
  if (w < 1) w = 1;
  if (h < 1) h = 1;
  long long shorter = w < h ? w : h;
  if (min_px > 0 && shorter < min_px) {
    w = (w * min_px + shorter - 1) / shorter;
    h = (h * min_px + shorter - 1) / shorter;
  }
  // A very elongated size (a hand-made schema) must not grow past the drawing: each side at most the frame's own,
  // or the minimum where the frame is smaller still.
  long long max_w = dw > min_px ? dw : min_px;
  long long max_h = dh > min_px ? dh : min_px;
  if (w > max_w) w = max_w;
  if (h > max_h) h = max_h;
  out_w = static_cast<int>(w);
  out_h = static_cast<int>(h);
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

// ---- Symbol drawings (issue #6) ---------------------------------------------------------
// Every category is drawn from a few primitives (lines, outlined rectangles, circles and half arcs) in a grid of
// -GLYPH_HALF..GLYPH_HALF units around the symbol's centre, pointing right (rot 0), in theme roles only. The tables are
// constant data in flash; the view draws them in a draw callback of the symbol's own block, so a drawing costs no
// LVGL object of its own (rule 8).
enum class GlyphOp : uint8_t { LINE, RECT, CIRCLE, ARC };

// LINE: (a,b)-(c,d). RECT: corners (a,b) and (c,d), outlined. CIRCLE: centre (a,b), radius c. ARC: centre (a,b), radius
// c, a half circle starting at d * 45 degrees (LVGL's angles: 0 right, 90 down), clockwise.
struct GlyphPrim {
  GlyphOp op;
  int8_t a, b, c, d;
};

struct Glyph {
  const GlyphPrim *prims = nullptr;
  uint8_t count = 0;
};

static constexpr int GLYPH_HALF = 8;
static constexpr int MAX_GLYPH_PRIMS = 8;

#define HVAC_GLYPH(name, ...) static constexpr GlyphPrim name[] = {__VA_ARGS__}
#define HVAC_L(a, b, c, d) GlyphPrim{GlyphOp::LINE, a, b, c, d}
#define HVAC_R(a, b, c, d) GlyphPrim{GlyphOp::RECT, a, b, c, d}
#define HVAC_C(a, b, r) GlyphPrim{GlyphOp::CIRCLE, a, b, r, 0}
#define HVAC_A(a, b, r, s) GlyphPrim{GlyphOp::ARC, a, b, r, s}
namespace glyphs {
HVAC_GLYPH(BO, HVAC_R(-6, -7, 6, 7), HVAC_L(-3, 4, 0, -3), HVAC_L(0, -3, 3, 4), HVAC_L(-3, 4, 3, 4));       // boiler, flame
HVAC_GLYPH(HP, HVAC_R(-7, -6, 7, 6), HVAC_C(0, 0, 4), HVAC_L(-3, -3, 3, 3), HVAC_L(-3, 3, 3, -3));         // heat pump, fan
HVAC_GLYPH(EH, HVAC_R(-7, -5, 7, 5), HVAC_L(-5, 0, -3, -3), HVAC_L(-3, -3, -1, 3), HVAC_L(-1, 3, 1, -3),    // heater coil
           HVAC_L(1, -3, 3, 3), HVAC_L(3, 3, 5, 0));
HVAC_GLYPH(PV, HVAC_R(-7, -5, 7, 5), HVAC_L(-7, 0, 7, 0), HVAC_L(-2, -5, -2, 5), HVAC_L(3, -5, 3, 5));     // panel, cells
HVAC_GLYPH(TK, HVAC_R(-5, -8, 5, 8), HVAC_L(-5, -4, 5, -4), HVAC_L(-5, 4, 5, 4));                          // tank
HVAC_GLYPH(PU, HVAC_C(0, 0, 7), HVAC_L(-4, -6, 7, 0), HVAC_L(-4, 6, 7, 0));                                // pump
HVAC_GLYPH(V2, HVAC_L(-7, -5, 7, 5), HVAC_L(-7, 5, 7, -5), HVAC_L(-7, -5, -7, 5), HVAC_L(7, -5, 7, 5),     // 2-way
           HVAC_L(0, 0, 0, -7), HVAC_L(-3, -7, 3, -7));
HVAC_GLYPH(V3, HVAC_L(-7, -4, 7, 4), HVAC_L(-7, 4, 7, -4), HVAC_L(-7, -4, -7, 4), HVAC_L(7, -4, 7, 4),     // 3-way
           HVAC_L(0, 0, -4, 7), HVAC_L(0, 0, 4, 7), HVAC_L(-4, 7, 4, 7));
HVAC_GLYPH(RA, HVAC_R(-7, -6, 7, 6), HVAC_L(-4, -6, -4, 6), HVAC_L(0, -6, 0, 6), HVAC_L(4, -6, 4, 6));     // radiator
HVAC_GLYPH(FH, HVAC_L(-7, -6, 7, -6), HVAC_L(7, -6, 7, -2), HVAC_L(7, -2, -7, -2), HVAC_L(-7, -2, -7, 2),  // loops
           HVAC_L(-7, 2, 7, 2), HVAC_L(7, 2, 7, 6), HVAC_L(7, 6, -7, 6));
HVAC_GLYPH(MF, HVAC_R(-7, -4, 7, 0), HVAC_L(-4, 0, -4, 6), HVAC_L(0, 0, 0, 6), HVAC_L(4, 0, 4, 6));        // manifold
HVAC_GLYPH(FN, HVAC_C(0, 0, 7), HVAC_C(0, 0, 2), HVAC_L(-5, -5, -1, -1), HVAC_L(5, 5, 1, 1),                // fan
           HVAC_L(-5, 5, -1, 1), HVAC_L(5, -5, 1, -1));
HVAC_GLYPH(DM, HVAC_R(-7, -7, 7, 7), HVAC_L(-5, 5, 5, -5), HVAC_C(0, 0, 1));                               // damper
HVAC_GLYPH(CH, HVAC_R(-7, -6, 7, 6), HVAC_L(0, -4, 0, 4), HVAC_L(-4, -2, 4, 2), HVAC_L(-4, 2, 4, -2));     // chiller
HVAC_GLYPH(HX, HVAC_R(-6, -7, 6, 7), HVAC_L(-6, -7, 6, 7));                                                // exchanger
HVAC_GLYPH(FL, HVAC_L(-7, 0, 0, -7), HVAC_L(0, -7, 7, 0), HVAC_L(7, 0, 0, 7), HVAC_L(0, 7, -7, 0),         // filter
           HVAC_L(0, -7, 0, 7));
HVAC_GLYPH(SN, HVAC_C(0, -2, 5), HVAC_L(0, 3, 0, 8), HVAC_L(-2, -2, 2, -2));                               // sensor
HVAC_GLYPH(CT, HVAC_R(-7, -6, 7, 6), HVAC_L(-4, -2, 4, -2), HVAC_L(-4, 2, 1, 2), HVAC_C(4, 2, 1));         // controller
HVAC_GLYPH(MT, HVAC_C(0, 0, 7), HVAC_L(0, 0, 4, -4), HVAC_L(-4, 4, 4, 4));                                 // meter
HVAC_GLYPH(CU, HVAC_R(-6, -6, 6, 6), HVAC_L(-6, -6, 6, 6), HVAC_L(-6, 6, 6, -6));                          // other
HVAC_GLYPH(BELL, HVAC_A(0, -1, 4, 4), HVAC_L(-4, -1, -4, 4), HVAC_L(4, -1, 4, 4), HVAC_L(-6, 4, 6, 4),     // bell
           HVAC_L(-1, 6, 1, 6), HVAC_L(0, -5, 0, -6));
}  // namespace glyphs
#undef HVAC_GLYPH
#undef HVAC_L
#undef HVAC_R
#undef HVAC_C
#undef HVAC_A

template <size_t N>
inline constexpr Glyph make_glyph(const GlyphPrim (&p)[N]) {
  static_assert(N > 0 && N <= MAX_GLYPH_PRIMS, "a glyph has 1..MAX_GLYPH_PRIMS primitives");
  return Glyph{p, static_cast<uint8_t>(N)};
}

// The drawing of a symbol category (docs/TESSERA.md 4, "Szimbólum-kategóriák"); `cu` and unknown kinds get a crossed box.
inline Glyph symbol_glyph(const char kind[3]) {
  struct Entry {
    const char *kind;
    Glyph glyph;
  };
  static const Entry TABLE[] = {
      {"bo", make_glyph(glyphs::BO)}, {"hp", make_glyph(glyphs::HP)}, {"eh", make_glyph(glyphs::EH)},
      {"pv", make_glyph(glyphs::PV)}, {"tk", make_glyph(glyphs::TK)}, {"pu", make_glyph(glyphs::PU)},
      {"v2", make_glyph(glyphs::V2)}, {"v3", make_glyph(glyphs::V3)}, {"ra", make_glyph(glyphs::RA)},
      {"fh", make_glyph(glyphs::FH)}, {"mf", make_glyph(glyphs::MF)}, {"fn", make_glyph(glyphs::FN)},
      {"dm", make_glyph(glyphs::DM)}, {"ch", make_glyph(glyphs::CH)}, {"hx", make_glyph(glyphs::HX)},
      {"fl", make_glyph(glyphs::FL)}, {"sn", make_glyph(glyphs::SN)}, {"ct", make_glyph(glyphs::CT)},
      {"mt", make_glyph(glyphs::MT)},
  };
  for (const auto &e : TABLE) {
    if (std::strcmp(kind, e.kind) == 0) return e.glyph;
  }
  return make_glyph(glyphs::CU);
}

inline Glyph bell_glyph() { return make_glyph(glyphs::BELL); }

// A glyph point turned by the symbol's rot (0 right, 1 down, 2 left, 3 up: clockwise on a screen whose y grows down).
inline void rotate_glyph_point(uint8_t rot, int x, int y, int &out_x, int &out_y) {
  switch (rot % 4) {
    case 1: out_x = -y; out_y = x; break;
    case 2: out_x = -x; out_y = -y; break;
    case 3: out_x = y; out_y = -x; break;
    default: out_x = x; out_y = y; break;
  }
}

// A glyph unit in pixels: the glyph's -GLYPH_HALF..GLYPH_HALF fills the box's shorter side less a margin.
inline int glyph_scale_px(int v, int side_px) {
  long long half = side_px / 2 - (side_px >= 16 ? 2 : 1);
  if (half < 1) half = 1;
  long long t = static_cast<long long>(v) * half;
  return static_cast<int>(t >= 0 ? (t + GLYPH_HALF / 2) / GLYPH_HALF : -((-t + GLYPH_HALF / 2) / GLYPH_HALF));
}

// A glyph with a circle or an arc keeps its proportions (it is drawn in the box's shorter side); one of only lines and
// rectangles (a tank, a boiler, a radiator) is stretched to the box on each axis, so a v3 symbol of its own size
// (symbol_box_px()) fills its box and the pipes meet its outline.
inline bool glyph_keeps_aspect(Glyph g) {
  for (int k = 0; k < g.count; ++k) {
    if (g.prims[k].op == GlyphOp::CIRCLE || g.prims[k].op == GlyphOp::ARC) return true;
  }
  return false;
}

// ---- Valve position (issue #6) --------------------------------------------------------------

// The categories that show a position bar: 2-way and 3-way valves and dampers.
inline bool symbol_has_position(const char kind[3]) {
  return std::strcmp(kind, "v2") == 0 || std::strcmp(kind, "v3") == 0 || std::strcmp(kind, "dm") == 0;
}

// The opening of an entity, 0..100, or -1: its current_position attribute (a valve, a cover used as a damper), else a
// state in percent (a sensor or number with the unit "%"). Unavailable entities have none.
inline int entity_position(const EntityState &e) {
  if (is_unavailable_state(e)) return -1;
  if (e.position >= 0) return e.position > 100 ? 100 : e.position;
  if (std::strcmp(e.unit, "%") != 0) return -1;
  char *end = nullptr;
  float v = std::strtof(e.state, &end);
  if (end == e.state || *end != '\0' || !std::isfinite(v)) return -1;
  if (v < 0.0f) v = 0.0f;
  if (v > 100.0f) v = 100.0f;
  return static_cast<int>(v + 0.5f);
}

// A current_position attribute as sent (a number; HA valves 0..100): -1 when it is missing or not a number.
inline int8_t clamp_position(double v, bool present) {
  if (!present || !std::isfinite(v)) return -1;
  if (v < 0) return 0;
  if (v > 100) return 100;
  return static_cast<int8_t>(v + 0.5);
}

// ---- Flow animation (issue #6) --------------------------------------------------------------

struct Dash {
  int width = 0;
  int gap = 0;
};

// A pipe's dash pattern in this second. The medium's own look (return-type media dashed, docs/TESSERA.md) stays on even
// phases; with the animation on, a flowing pipe steps to another pattern on odd phases (once a second, on_tick), so a
// flowing pipe blinks between two patterns while an idle one stands still. LVGL anchors a dash pattern to the screen,
// so a pattern cannot slide along the pipe: it steps. `unit` is ui::px(1).
inline Dash pipe_dash(bool medium_dashed, PipeFlow flow, bool animate, uint32_t phase, int unit) {
  if (unit < 1) unit = 1;
  bool step = animate && flow == PipeFlow::FLOWING && (phase & 1u);
  if (medium_dashed) return step ? Dash{4 * unit, 8 * unit} : Dash{8 * unit, 4 * unit};
  return step ? Dash{3 * unit, 3 * unit} : Dash{0, 0};
}

// ---- Alarms of a bell (issue #6) ------------------------------------------------------------

inline bool bell_entity_alarms(const BellRec &b, const EntityState &e) {
  return is_alarm_active(e) || (b.unavail && is_alarm_unavailable(e));
}

// The entity slots of a bell that alarm now, in the bell's order, without repeats; their count.
inline int bell_alarm_slots(const BellRec &b, const EntityState states[MAX_ENTITIES], int8_t out[MAX_BELL_ENTITIES]) {
  int n = 0;
  for (int k = 0; k < b.count && k < MAX_BELL_ENTITIES; ++k) {
    int8_t idx = b.entity_idxs[k];
    if (idx < 0 || idx >= MAX_ENTITIES) continue;
    bool seen = false;
    for (int j = 0; j < n; ++j) seen = seen || out[j] == idx;
    if (seen || !bell_entity_alarms(b, states[idx])) continue;
    out[n++] = idx;
  }
  return n;
}

// The translation key of an alarm list's title: "ok" with none, "alarm_one", "alarm_many" (with {n}).
inline const char *alarm_title_key(int count) {
  if (count <= 0) return "ok";
  return count == 1 ? "alarm_one" : "alarm_many";
}

// A translated text with every "{n}" replaced by the number.
inline void fill_count(const char *tmpl, int n, char *out, size_t out_sz) {
  if (!out || !out_sz) return;
  size_t o = 0;
  for (const char *p = tmpl ? tmpl : ""; *p && o + 1 < out_sz;) {
    if (p[0] == '{' && p[1] == 'n' && p[2] == '}') {
      char num[12];
      std::snprintf(num, sizeof(num), "%d", n);
      for (const char *q = num; *q && o + 1 < out_sz; ++q) out[o++] = *q;
      p += 3;
    } else {
      out[o++] = *p++;
    }
  }
  out[o] = '\0';
}

// A translated text with "{name}" replaced (the confirmation's question).
inline void fill_name(const char *tmpl, const char *name, char *out, size_t out_sz) {
  if (!out || !out_sz) return;
  size_t o = 0;
  for (const char *p = tmpl ? tmpl : ""; *p && o + 1 < out_sz;) {
    if (std::strncmp(p, "{name}", 6) == 0) {
      for (const char *q = name ? name : ""; *q && o + 1 < out_sz; ++q) out[o++] = *q;
      p += 6;
    } else {
      out[o++] = *p++;
    }
  }
  out[o] = '\0';
}

// The text drawn on a bell: nothing while all is well (no "0"), else the count.
inline const char *bell_count_text(int active) {
  static const char *const NUMS[] = {"",   "1",  "2",  "3",  "4",  "5",  "6",  "7",  "8",  "9",
                                     "10", "11", "12", "13", "14", "15", "16", "17", "18"};
  static_assert(sizeof(NUMS) / sizeof(NUMS[0]) == MAX_BELL_ENTITIES + 1, "a count text for every bell entity");
  if (active <= 0) return "";
  if (active > MAX_BELL_ENTITIES) active = MAX_BELL_ENTITIES;
  return NUMS[active];
}

// The bell whose square (side bell_sz around its mapped centre), grown by slop_px, holds the tap; -1 if none.
inline int hit_test_bell(const SchemaDoc &doc, const Viewport &vp, int tap_x, int tap_y, int bell_sz, int slop_px) {
  if (!doc.valid || vp.dw <= 0 || vp.dh <= 0) return -1;
  int best = -1;
  long long best_d2 = 0;
  for (int i = 0; i < doc.bell_count; ++i) {
    long long dx = tap_x - map_x(vp, doc.bells[i].x);
    long long dy = tap_y - map_y(vp, doc.bells[i].y);
    long long lim = bell_sz / 2 + slop_px;
    if (dx > lim || -dx > lim || dy > lim || -dy > lim) continue;
    long long d2 = dx * dx + dy * dy;
    if (best < 0 || d2 < best_d2) {
      best = i;
      best_d2 = d2;
    }
  }
  return best;
}

// ---- The card's entity list (issue #6) ------------------------------------------------------

struct CardRow {
  int8_t entity_idx = -1;
  bool toggle = false;  // a symbol with act "t" switches it: the row has a large switch
};

// The rows of the card's list: every slot with an entity, in slot order; toggles where the schema switches it.
inline int card_rows(const SchemaDoc &doc, const EntityState states[MAX_ENTITIES], CardRow rows[MAX_ENTITIES]) {
  int n = 0;
  for (int i = 0; i < MAX_ENTITIES; ++i) {
    if (!states[i].entity_id[0]) continue;
    CardRow r;
    r.entity_idx = static_cast<int8_t>(i);
    for (int k = 0; doc.valid && k < doc.symbol_count; ++k) {
      if (doc.symbols[k].act == 't' && doc.symbols[k].entity_idx == i) r.toggle = true;
    }
    rows[n++] = r;
  }
  return n;
}

// Whether a switchable entity is on now (its switch shows the knob on the right and the GOOD tone).
inline bool entity_is_on(const EntityState &e) {
  if (is_unavailable_state(e)) return false;
  return std::strcmp(e.state, "on") == 0 || std::strcmp(e.state, "open") == 0 || std::strcmp(e.state, "opening") == 0 ||
         std::strcmp(e.state, "heat") == 0 || std::strcmp(e.state, "cool") == 0 || std::strcmp(e.state, "auto") == 0;
}

// Where the card puts its drawing and its list: the list on the right on a wide card, below on a tall one.
struct CardSplit {
  int map_w = 0, map_h = 0;
  int list_x = 0, list_y = 0, list_w = 0, list_h = 0;
};

inline CardSplit card_split(int width, int height, int min_list_px) {
  CardSplit s;
  if (width <= 0 || height <= 0) return s;
  if (width * 5 >= height * 6) {
    int lw = width * 2 / 5;
    if (lw < min_list_px) lw = min_list_px;
    if (lw > width / 2) lw = width / 2;
    s.map_w = width - lw;
    s.map_h = height;
    s.list_x = s.map_w;
    s.list_w = lw;
    s.list_h = height;
  } else {
    int lh = height * 2 / 5;
    if (lh < min_list_px) lh = min_list_px;
    if (lh > height / 2) lh = height / 2;
    s.map_w = width;
    s.map_h = height - lh;
    s.list_y = s.map_h;
    s.list_w = width;
    s.list_h = lh;
  }
  return s;
}

// The list row under a tap, -1 for none: rows of row_h from list_y, only the `shown` ones.
inline int card_row_at(int tap_x, int tap_y, const CardSplit &s, int row_h, int shown) {
  if (row_h <= 0 || tap_x < s.list_x || tap_x >= s.list_x + s.list_w || tap_y < s.list_y) return -1;
  int r = (tap_y - s.list_y) / row_h;
  return r < shown ? r : -1;
}

// How many rows of row_h fit in a height.
inline int rows_that_fit(int height, int row_h) {
  if (row_h <= 0 || height <= 0) return 0;
  int n = height / row_h;
  return n > MAX_ENTITIES ? MAX_ENTITIES : n;
}

// A rectangle test for the keys of a popup (x, y, w, h).
inline bool in_rect(int px, int py, int x, int y, int w, int h) { return px >= x && px < x + w && py >= y && py < y + h; }

// How high the question above a popup's keys is: two lines, and never less than the round close key beside it (`key`).
// With less, a finger on the lower part of the close key switches.
constexpr int question_height(int line, int key) { return 2 * line > key ? 2 * line : key; }

// ---- The tile's memory price (Tessera rule 8, issue #3) ---------------------------------

// Every LVGL object of the view is made up front for the wire capacities (MAX_*, docs/TESSERA.md 4.3, the same as the
// card's exporter), so the full capacity is the worst case and also the usual one. FIRMWARE_API.md's figures: an LVGL
// label about 100 B, a block about 80 B; a line is an object with its points pointer and count, counted as 96 B.
static constexpr int LV_LABEL_BYTES = 100;
static constexpr int LV_BLOCK_BYTES = 80;
static constexpr int LV_LINE_BYTES = 96;
// A draw callback on a part (lv_obj_add_event_cb: its entry and its slot in the part's event list, the part already
// has its list from ui::takes_taps): issue #6's symbol and bell drawings.
static constexpr int LV_EVENT_BYTES = 32;
// The ESP32's lv_point_precise_t (two int32_t, LV_USE_FLOAT off) and pointer.
static constexpr int CHIP_POINT_BYTES = 8;
static constexpr int CHIP_POINTER_BYTES = 4;

// The view's LVGL objects: one line per pipe (its flow is told by its width, opacity and dash, not by a second line), a
// block per symbol and per bell with a draw callback that draws its picture and its marks (issue #6: no label, no
// object per stroke), a value label per label, the status text and the layer.
inline constexpr int view_lvgl_bytes() {
  return LV_LABEL_BYTES                                         // status text
         + LV_BLOCK_BYTES                                       // layer
         + MAX_PIPES * LV_LINE_BYTES                            // pipe
         + MAX_SYMBOLS * (LV_BLOCK_BYTES + LV_EVENT_BYTES)      // symbol block, its drawing
         + MAX_LABELS * LV_LABEL_BYTES                          // value labels
         + MAX_BELLS * (LV_BLOCK_BYTES + LV_EVENT_BYTES);       // bell block, its drawing
}

// What the view keeps besides its objects: the parsed schema, the entity states, the pipes' points, a pointer per
// object and 80 B for its numbers and flags. The schema's 1280 B join buffer is not kept: it lives only while parsing. The pure
// structs have no pointers, so their sizeof is the same on the host and the chip; the view's own sizeof on the chip is
// held to this figure by a static_assert in hvac_drawer.cpp.
inline constexpr int view_object_count() { return 2 + MAX_PIPES + MAX_SYMBOLS + MAX_LABELS + MAX_BELLS; }

inline constexpr int view_member_bytes() {
  return static_cast<int>(sizeof(SchemaDoc)) + static_cast<int>(sizeof(EntityState)) * MAX_ENTITIES +
         MAX_PIPES * MAX_PIPE_PTS * CHIP_POINT_BYTES + view_object_count() * CHIP_POINTER_BYTES + 80;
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

// Nearest interactive (toggle) symbol whose drawn box (symbol_box_px() around the mapped
// centre, same uniform mapping and the same min_px as the drawing, issue #4), grown by
// slop_px on every side, contains the tap; -1 if none. Overlaps go to the nearest centre.
inline int hit_test_symbol(const SchemaDoc &doc, const Viewport &vp, int tap_x, int tap_y, int sym_sz, int slop_px,
                           int min_px = 0) {
  if (!doc.valid || vp.dw <= 0 || vp.dh <= 0) return -1;
  int best = -1;
  long long best_d2 = 0;
  for (int i = 0; i < doc.symbol_count; ++i) {
    const SymbolRec &s = doc.symbols[i];
    if (s.act != 't' || s.entity_idx < 0) continue;
    int box_w = sym_sz;
    int box_h = sym_sz;
    symbol_box_px(s, vp.dw, vp.dh, sym_sz, min_px, box_w, box_h);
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
