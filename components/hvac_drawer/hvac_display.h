#pragma once

// The picture tile's part without LVGL or ESPHome (docs/DISPLAY.md, `hvac-display` 1 to 3): reads the attributes the
// `hvac_drawer` integration gives its image entity, and computes where everything stands. Pure functions, so
// tests/test_display.cpp runs them on a computer. Whatever comes in is checked here: nothing in the attributes can
// write outside a buffer or put a half character on the glass.

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace hvac_drawer {
namespace display {

static constexpr int FMT = 3;           // 3: names, trend, history, alarm list; 2: state colours; 1: plain
static constexpr int MAX_SLOTS = 120;
static constexpr int MAX_TAPS = 40;
static constexpr int MAX_COORD = 1280;
static constexpr int MIN_SIDE = 200;       // a picture's side, as the integration takes it
static constexpr int MAX_SIDE = 1280;
static constexpr int PIECE_BYTES = 48;     // Tessera cuts a list's text here
static constexpr int MAX_PIECES = 64;      // more than 2600 bytes of data can hold in full pieces
static constexpr int TEXT_BYTES = 16;      // 12 bytes of the contract, room for a longer one, and the NUL
static constexpr int NAME_BYTES = 28;      // 24 UTF-8 bytes of the contract and the NUL
static constexpr int MAX_ALARM_NAMES = 12;
static constexpr size_t ALARM_LISTS_BYTES = 2068;  // `an` (at most 1979) and `a` (at most 791), at most 2065 together
static constexpr size_t ALARM_LINES_BYTES = MAX_ALARM_NAMES * NAME_BYTES;  // one bell's names, a line each
// "2" and the size, the longest record of a slot (V, 10) and of a tap (T, 10) each, and the NUL.
static constexpr size_t D_BYTES = 5 + MAX_SLOTS * 10 + MAX_TAPS * 10 + 1;
static constexpr size_t V_BYTES = 2600;    // all of a tile's data is at most this
static constexpr size_t S_BYTES = MAX_SLOTS + 1;
static constexpr size_t ENTITY_BYTES = 128;

// Why nothing is drawn. The first ones are a person's to solve and have words of their own in translations/; the
// others are a fault of the sender or a cut message, shown as "bad description" with their code.
enum class Issue : uint8_t {
  NONE,
  NO_ENTITY,     // nothing chosen in the editor
  WAITING,       // chosen, no data yet
  UNAVAILABLE,   // the entity is gone or unavailable
  NOT_OURS,      // an image entity without the integration's attributes
  UNKNOWN_FMT,   // a newer format than this plugin reads
  TOO_LARGE,     // Tessera could not send it
  COUNT,         // d, v or s does not hold `n` elements
  BAD_REV,
  BAD_PIECE,
  TOO_LONG,
  BAD_HEADER,
  BAD_RECORD,
  BAD_FIELD,
  BAD_COORD,
  BAD_ORDER,     // a slot after the first tap
  TOO_MANY,
};

// The text key of an issue, and the code beside "bad_data".
inline const char *issue_key(Issue i) {
  switch (i) {
    case Issue::NO_ENTITY:   return "pic_no_entity";
    case Issue::WAITING:     return "pic_no_data";
    case Issue::UNAVAILABLE: return "pic_unavailable";
    case Issue::NOT_OURS:    return "pic_not_ours";
    case Issue::UNKNOWN_FMT: return "pic_unknown_fmt";
    case Issue::TOO_LARGE:   return "pic_too_large";
    case Issue::COUNT:       return "pic_count";
    default:                 return "pic_bad_data";
  }
}
inline const char *issue_code(Issue i) {
  switch (i) {
    case Issue::BAD_REV:    return "bad_rev";
    case Issue::BAD_PIECE:  return "bad_piece";
    case Issue::TOO_LONG:   return "too_long";
    case Issue::BAD_HEADER: return "bad_header";
    case Issue::BAD_RECORD: return "bad_record";
    case Issue::BAD_FIELD:  return "bad_field";
    case Issue::BAD_COORD:  return "bad_coord";
    case Issue::BAD_ORDER:  return "bad_order";
    case Issue::TOO_MANY:   return "too_many";
    default:                return "";
  }
}

// ---- The description ----

struct Slot {
  int16_t x = 0, y = 0, w = 0;  // the picture's pixels; what they are of each kind: docs/DISPLAY.md 3
  char kind = 0;                // V M P F A
  uint8_t size = 0;             // V: 0 small, 1 medium, 2 large
  char opt = 0;                 // V: l c r, F: n e s w
  char state = '-';             // its character of `s`
  char trend = '.';             // its character of `t` ('+', '-', '=', '.')
  bool has_trend = false;       // V: d version '2' trend flag == '1'
  char text[TEXT_BYTES] = {};   // its text of `v`
};
struct Tap {
  int16_t x = 0, y = 0, w = 0, h = 0;
  bool confirm = false;
  bool is_select = false;        // d 'T' flag == '2' (select / input_select picker popup)
  bool is_number = false;        // d 'T' flag == '3' (number / input_number setpoint popup)
  char name[NAME_BYTES] = {};   // optional short name from `tn`
};
struct Doc {
  Issue issue = Issue::NO_ENTITY;
  int16_t width = 0, height = 0;
  uint8_t slot_count = 0, tap_count = 0;
  bool tinted = false;          // true in fmt >= 2 when the picture itself carries state colours
  char rev[9] = {};
  char pic[9] = {};             // the picture's version: its own in fmt >= 2 (a new one for every state colour), else `rev`
  char alt[ENTITY_BYTES] = {};  // the light picture's entity, "" for none
  char alarm_lists[ALARM_LISTS_BYTES] = {};  // `an`, NUL, `a`, NUL: one buffer, as both cannot be at their longest
  uint16_t alarm_active_at = 0;              // where `a` starts
  const char *alarm_names() const { return alarm_lists; }
  const char *alarm_active() const { return alarm_lists + alarm_active_at; }
  Slot slots[MAX_SLOTS];
  Tap taps[MAX_TAPS];
};

// What a tile's data says, as the JSON has it: a null pointer for a text that is not there or is no text.
struct Input {
  bool chosen = false;           // an entity is chosen in the editor
  const char *wait = nullptr;    // Tessera's word when it has no data
  const char *state = nullptr;
  bool has_fmt = false;
  int fmt = 0;
  const char *rev = nullptr, *p = nullptr, *alt = nullptr;
  bool has_n = false;
  int n = 0;
  const char *const *d = nullptr, *const *v = nullptr, *const *s = nullptr;  // pieces, null for one that is no text
  int d_count = 0, v_count = 0, s_count = 0;                                 // -1: the attribute is no list
  const char *const *t = nullptr, *const *tn = nullptr, *const *an = nullptr, *const *a = nullptr;
  int t_count = 0, tn_count = 0, an_count = 0, a_count = 0;
};

// Two lowercase base36 digits, -1 for anything else. Reads p[1] only when p[0] is a digit.
inline int base36(const char *p) {
  int out = 0;
  for (int i = 0; i < 2; ++i) {
    const char c = p[i];
    int digit;
    if (c >= '0' && c <= '9') digit = c - '0';
    else if (c >= 'a' && c <= 'z') digit = c - 'a' + 10;
    else return -1;
    out = out * 36 + digit;
  }
  return out;
}

// Joins pieces into `out`. Never writes over its end, also when the pieces are longer than agreed.
inline Issue join(const char *const *pieces, int count, char *out, size_t size) {
  if (size) out[0] = '\0';
  if (count < 0) return Issue::BAD_PIECE;
  if (count > MAX_PIECES) return Issue::TOO_LONG;
  size_t at = 0;
  for (int i = 0; i < count; ++i) {
    if (!pieces || !pieces[i]) return Issue::BAD_PIECE;
    size_t len = 0;
    while (len <= static_cast<size_t>(PIECE_BYTES) && pieces[i][len]) ++len;
    if (len > static_cast<size_t>(PIECE_BYTES)) return Issue::BAD_PIECE;
    if (at + len >= size) return Issue::TOO_LONG;
    std::memcpy(out + at, pieces[i], len);
    at += len;
    out[at] = '\0';
  }
  return Issue::NONE;
}

// The length of the valid UTF-8 character at `p` (a NUL ends the text), 0 for a byte that starts none. Reads at most
// `max_len` bytes (at least one): a character longer than that is 0 too.
inline int utf8_len(const char *p, std::ptrdiff_t max_len = 4) {
  const uint8_t *b = reinterpret_cast<const uint8_t *>(p);
  if (b[0] < 0x80) return 1;
  const int len = b[0] >= 0xC2 && b[0] <= 0xDF ? 2 : (b[0] & 0xF0) == 0xE0 ? 3 : b[0] >= 0xF0 && b[0] <= 0xF4 ? 4 : 0;
  if (len > max_len) return 0;
  for (int i = 1; i < len; ++i)
    if ((b[i] & 0xC0) != 0x80) return 0;
  if (len == 3 && ((b[0] == 0xE0 && b[1] < 0xA0) || (b[0] == 0xED && b[1] > 0x9F))) return 0;  // overlong, surrogate
  if (len == 4 && ((b[0] == 0xF0 && b[1] < 0x90) || (b[0] == 0xF4 && b[1] > 0x8F))) return 0;  // overlong, too large
  return len;
}

// Copies the text from `from` to `to` (not included) with whole characters only: a broken byte becomes "?", a control
// character a space, and a text longer than the buffer ends in "…".
inline void copy_text(char *out, size_t size, const char *from, const char *to) {
  static constexpr size_t DOTS = 3;
  if (!out || !size) return;
  if (!from || !to) {
    out[0] = '\0';
    return;
  }
  size_t at = 0, cut = 0;  // `cut`: the end of the last character after which the dots still fit
  while (from < to) {
    const int len = utf8_len(from, to - from);
    const size_t need = len ? static_cast<size_t>(len) : 1;
    if (at + need >= size) {
      at = cut;
      if (cut + DOTS < size) {
        std::memcpy(out + cut, "\xE2\x80\xA6", DOTS);
        at += DOTS;
      }
      break;
    }
    if (len == 0) out[at] = '?';
    else if (len == 1) out[at] = static_cast<uint8_t>(*from) < 0x20 || *from == 0x7F ? ' ' : *from;
    else std::memcpy(out + at, from, need);
    at += need;
    from += need;
    if (at + DOTS < size) cut = at;
  }
  out[at] = '\0';
}

// Convenience overload for NUL-terminated strings.
inline void copy_text(char *out, size_t size, const char *src) {
  if (!out || !size) return;
  if (!src) {
    out[0] = '\0';
    return;
  }
  copy_text(out, size, src, src + std::strlen(src));
}

// Cuts `v` at its "|" into the slots' texts. False when it does not hold exactly `n` of them.
inline bool split_texts(const char *v, int n, Slot *slots) {
  if (n <= 0) return n == 0 && !v[0];
  int i = 0;
  const char *from = v;
  for (const char *p = v;; ++p) {
    if (*p && *p != '|') continue;
    if (i >= n) return false;
    copy_text(slots[i++].text, TEXT_BYTES, from, p);
    if (!*p) break;
    from = p + 1;
  }
  return i == n;
}

inline bool split_states(const char *s, int n, Slot *slots) {
  if (n < 0 || std::strlen(s) != static_cast<size_t>(n)) return false;
  for (int i = 0; i < n; ++i) slots[i].state = s[i];
  return true;
}

inline bool valid_rev(const char *rev) {
  if (!rev) return false;
  for (int i = 0; i < 8; ++i)
    if (!((rev[i] >= '0' && rev[i] <= '9') || (rev[i] >= 'a' && rev[i] <= 'f'))) return false;
  return !rev[8];
}

// domain.object_id of a-z, 0-9 and _: it goes into an address, so nothing else may be in it.
inline bool valid_entity(const char *id) {
  if (!id) return false;
  int dots = 0;
  size_t len = 0;
  for (; id[len]; ++len) {
    const char c = id[len];
    if (len + 1 >= ENTITY_BYTES) return false;
    if (c == '.') {
      if (!len || !id[len + 1]) return false;
      ++dots;
    } else if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) {
      return false;
    }
  }
  return dots == 1;
}

// Reads `d` (joined). Fills width, height, slots and taps; a letter or a field it does not know is an error.
inline Issue parse_description(const char *d, Doc &doc) {
  size_t left = std::strlen(d);
  if (left < 5 || (d[0] != '1' && d[0] != '2')) return Issue::BAD_HEADER;
  const bool is_v3 = d[0] == '2';
  const int width = base36(d + 1), height = base36(d + 3);
  if (width < MIN_SIDE || width > MAX_SIDE || height < MIN_SIDE || height > MAX_SIDE) return Issue::BAD_HEADER;
  doc.width = static_cast<int16_t>(width);
  doc.height = static_cast<int16_t>(height);
  doc.slot_count = doc.tap_count = 0;
  d += 5;
  left -= 5;
  // Takes the next number of the record; -1 in `bad` when it is none, -2 when it is beyond every picture.
  int bad = 0;
  auto number = [&d, &left, &bad]() -> int16_t {
    const int v = left >= 2 ? base36(d) : -1;
    if (v < 0) bad = -1;
    else if (v > MAX_COORD && !bad) bad = -2;
    if (v < 0) return 0;
    d += 2;
    left -= 2;
    return static_cast<int16_t>(v);
  };
  // Takes the next character when it is one of `of`.
  auto one = [&d, &left, &bad](const char *of) -> char {
    if (!left || !std::strchr(of, *d)) {
      bad = -1;
      return 0;
    }
    --left;
    return *d++;
  };
  while (left) {
    const char kind = *d++;
    --left;
    bad = 0;
    if (kind == 'T') {
      if (doc.tap_count >= MAX_TAPS) return Issue::TOO_MANY;
      Tap &t = doc.taps[doc.tap_count];
      t.x = number();
      t.y = number();
      t.w = number();
      t.h = number();
      const char tc = one("0123");
      t.confirm = tc == '1';
      t.is_select = tc == '2';
      t.is_number = tc == '3';
      if (!bad) ++doc.tap_count;
    } else {
      if (kind != 'V' && kind != 'M' && kind != 'P' && kind != 'F' && kind != 'A') return Issue::BAD_RECORD;
      if (doc.tap_count) return Issue::BAD_ORDER;
      if (doc.slot_count >= MAX_SLOTS) return Issue::TOO_MANY;
      Slot &s = doc.slots[doc.slot_count];
      s = Slot{};
      s.kind = kind;
      s.x = number();
      s.y = number();
      if (kind == 'V' || kind == 'P') s.w = number();
      if (kind == 'V') {
        s.size = static_cast<uint8_t>(one("012") - '0');
        s.opt = one("lcr");
        if (is_v3) s.has_trend = one("01") == '1';
      } else if (kind == 'F') {
        s.opt = one("nesw");
      }
      if (!bad) ++doc.slot_count;
    }
    if (bad) return bad == -2 ? Issue::BAD_COORD : Issue::BAD_FIELD;
  }
  return Issue::NONE;
}

// Everything of a tile's data into `doc` (a fresh one). `scratch` is for the joined texts, at least V_BYTES. The issue is
// also in doc.issue; with any issue nothing of the description may be drawn.
inline Issue load(const Input &in, char *scratch, size_t scratch_size, Doc &doc) {
  auto no = [&doc](Issue i) { return doc.issue = i; };
  doc.alt[0] = '\0';  // a Doc used before keeps no light picture of another drawing
  doc.tinted = false;
  if (!in.chosen) return no(Issue::NO_ENTITY);
  if (in.wait && in.wait[0]) {
    if (!std::strcmp(in.wait, "too_large")) return no(Issue::TOO_LARGE);
    if (!std::strcmp(in.wait, "wrong_entity")) return no(Issue::NOT_OURS);
    return no(Issue::WAITING);
  }
  if (!in.state || !in.state[0]) return no(Issue::WAITING);
  // "unknown" is an image entity's state until its picture has a time: with the attributes there it is as good as any.
  if (!std::strcmp(in.state, "unavailable") || (!in.has_fmt && !std::strcmp(in.state, "unknown")))
    return no(Issue::UNAVAILABLE);
  if (!in.has_fmt) return no(Issue::NOT_OURS);
  if (in.fmt < 1 || in.fmt > FMT) return no(Issue::UNKNOWN_FMT);
  if (!valid_rev(in.rev)) return no(Issue::BAD_REV);
  std::memcpy(doc.rev, in.rev, 9);
  const bool has_p = valid_rev(in.p);
  if (in.fmt == 2 && !has_p) return no(Issue::BAD_REV);
  if (in.fmt >= 3 && in.p && in.p[0] && !has_p) return no(Issue::BAD_REV);
  doc.tinted = in.fmt >= 2 && has_p;
  std::memcpy(doc.pic, doc.tinted ? in.p : in.rev, 9);
  if (valid_entity(in.alt)) std::snprintf(doc.alt, sizeof(doc.alt), "%s", in.alt);
  if (!in.has_n || in.n < 0 || in.n > MAX_SLOTS) return no(Issue::COUNT);
  Issue i = join(in.d, in.d_count, scratch, scratch_size < D_BYTES ? scratch_size : D_BYTES);
  if (i != Issue::NONE) return no(i);
  i = parse_description(scratch, doc);
  if (i != Issue::NONE) return no(i);
  if (doc.slot_count != in.n) return no(Issue::COUNT);
  i = join(in.v, in.v_count, scratch, scratch_size < V_BYTES ? scratch_size : V_BYTES);
  if (i != Issue::NONE) return no(i);
  if (!split_texts(scratch, in.n, doc.slots)) return no(Issue::COUNT);
  i = join(in.s, in.s_count, scratch, scratch_size < S_BYTES ? scratch_size : S_BYTES);
  if (i != Issue::NONE) return no(i == Issue::TOO_LONG ? Issue::COUNT : i);
  if (!split_states(scratch, in.n, doc.slots)) return no(Issue::COUNT);
  // Optional fmt 3 attributes: t (trend marks), tn (tap names), an/a (alarm names & active indices).
  doc.alarm_lists[0] = '\0';
  doc.alarm_active_at = 0;
  if (in.fmt >= 3) {
    if (in.t && in.t_count > 0) {
      if (join(in.t, in.t_count, scratch, scratch_size < S_BYTES ? scratch_size : S_BYTES) == Issue::NONE &&
          std::strlen(scratch) == static_cast<size_t>(in.n)) {
        for (int k = 0; k < in.n; ++k) doc.slots[k].trend = scratch[k];
      }
    }
    if (in.tn && in.tn_count > 0) {
      if (join(in.tn, in.tn_count, scratch, scratch_size < V_BYTES ? scratch_size : V_BYTES) == Issue::NONE) {
        int ti = 0;
        const char *from = scratch;
        for (const char *ptr = scratch;; ++ptr) {
          if (*ptr && *ptr != '|') continue;
          if (ti < doc.tap_count) copy_text(doc.taps[ti].name, NAME_BYTES, from, ptr);
          ++ti;
          if (!*ptr) break;
          from = ptr + 1;
        }
      }
    }
    // A list that cannot be read is an empty one: the bells still show how many alarms there are.
    auto keep = [&doc](const char *const *pieces, int count, size_t at) {
      char *out = doc.alarm_lists + at;
      if (!pieces || count <= 0 || join(pieces, count, out, ALARM_LISTS_BYTES - at) != Issue::NONE) out[0] = '\0';
      return at + std::strlen(out) + 1;
    };
    const size_t names = keep(in.an, in.an_count, 0);
    if (names < ALARM_LISTS_BYTES) {
      doc.alarm_active_at = static_cast<uint16_t>(names);
      keep(in.a, in.a_count, names);
    }
  }
  return doc.issue = Issue::NONE;
}

// Extracts the active alarm names for the `bell_ord`-th A slot (0-based) into `out` (one name per line).
// Returns the number of active names written.
inline int active_alarm_list(const Doc &doc, int bell_ord, char *out, size_t size) {
  if (size) out[0] = '\0';
  if (bell_ord < 0 || !doc.alarm_names()[0] || !doc.alarm_active()[0] || !size) return 0;
  // Find the bell_ord-th ';'-separated group in `an`.
  const char *ng = doc.alarm_names();
  for (int b = 0; b < bell_ord; ++b) {
    ng = std::strchr(ng, ';');
    if (!ng) return 0;
    ++ng;
  }
  const char *ng_end = std::strchr(ng, ';');
  if (!ng_end) ng_end = ng + std::strlen(ng);
  // Find the bell_ord-th '|'-separated group in `a`.
  const char *ag = doc.alarm_active();
  for (int b = 0; b < bell_ord; ++b) {
    ag = std::strchr(ag, '|');
    if (!ag) return 0;
    ++ag;
  }
  const char *ag_end = std::strchr(ag, '|');
  if (!ag_end) ag_end = ag + std::strlen(ag);
  // Split names inside ng..ng_end.
  const char *n_from[MAX_ALARM_NAMES] = {};
  const char *n_to[MAX_ALARM_NAMES] = {};
  int n_count = 0;
  const char *s = ng;
  for (const char *p = ng; p <= ng_end && n_count < MAX_ALARM_NAMES; ++p) {
    if (p == ng_end || *p == '|') {
      n_from[n_count] = s;
      n_to[n_count] = p;
      ++n_count;
      s = p + 1;
    }
  }
  size_t at = 0;
  int written = 0;
  for (const char *p = ag; p < ag_end; ++p) {
    const int idx = (*p >= '0' && *p <= '9') ? (*p - '0') : (*p >= 'a' && *p <= 'z') ? (*p - 'a' + 10) : -1;
    if (idx < 0 || idx >= n_count) continue;
    char name[NAME_BYTES] = {};
    copy_text(name, sizeof(name), n_from[idx], n_to[idx]);
    if (!name[0]) continue;
    const size_t nlen = std::strlen(name);
    if (at + nlen + (written ? 1 : 0) + 1 >= size) break;
    if (written) out[at++] = '\n';
    std::memcpy(out + at, name, nlen);
    at += nlen;
    out[at] = '\0';
    ++written;
  }
  return written;
}

// What a tapped bell opens a popup with: its names, else how many alarms it has (`count`), else nothing.
struct BellList {
  int names = 0, count = 0;
};
inline int whole(const char *text, int most);
inline BellList bell_list(const Doc &doc, int slot, char *out, size_t size) {
  BellList list;
  if (size) out[0] = '\0';
  if (slot < 0 || slot >= doc.slot_count || doc.slots[slot].kind != 'A') return list;
  int bell = 0;
  for (int i = 0; i < slot; ++i) bell += doc.slots[i].kind == 'A';
  list.names = active_alarm_list(doc, bell, out, size);
  const int count = whole(doc.slots[slot].text, 999999);
  list.count = count > 0 ? count : 0;
  return list;
}

// Whether two descriptions have the same parts in the same places. The integration raises `rev` with every change of
// them; this keeps a wrong `rev` from putting a value in another's place.
inline bool same_layout(const Doc &a, const Doc &b) {
  if (a.width != b.width || a.height != b.height || a.slot_count != b.slot_count || a.tap_count != b.tap_count) return false;
  for (int i = 0; i < a.slot_count; ++i) {
    const Slot &p = a.slots[i], &q = b.slots[i];
    if (p.kind != q.kind || p.x != q.x || p.y != q.y || p.w != q.w || p.size != q.size || p.opt != q.opt) return false;
  }
  for (int i = 0; i < a.tap_count; ++i) {
    const Tap &p = a.taps[i], &q = b.taps[i];
    if (p.x != q.x || p.y != q.y || p.w != q.w || p.h != q.h || p.confirm != q.confirm) return false;
  }
  return true;
}

// Whether a tap sent for `entity` and `rev` is one on this drawing: after a change its index means another part.
inline bool same_drawing(const Doc &doc, const char *own_entity, const char *entity, const char *rev) {
  return doc.issue == Issue::NONE && std::strcmp(own_entity, entity) == 0 && std::strcmp(doc.rev, rev) == 0;
}

// The address of the picture for a look; "" when there is none to ask for.
inline bool picture_url(const Doc &doc, const char *entity, bool dark, char *out, size_t size) {
  if (size) out[0] = '\0';
  const char *id = !dark && doc.alt[0] ? doc.alt : entity;
  if (doc.issue != Issue::NONE || !valid_entity(id)) return false;
  const int len = std::snprintf(out, size, "/api/image_proxy/%s?v=%s", id, doc.pic);
  if (len > 0 && static_cast<size_t>(len) < size) return true;
  if (size) out[0] = '\0';
  return false;
}

// The whole number 0 to `most` a text holds (P: percent, A: alarms), -1 for anything else.
inline int whole(const char *text, int most) {
  int out = 0, digits = 0;
  for (; *text; ++text) {
    if (*text < '0' || *text > '9' || ++digits > 6) return -1;
    out = out * 10 + (*text - '0');
  }
  return !digits ? -1 : out > most ? most : out;
}

// Whether the drawing a popup was opened from is gone: another `rev`, or the entity has no drawing now. The popup's index
// may mean another part there, and the integration refuses what it sends.
inline bool drawing_gone(const char *wait, const char *state, const char *rev, const char *own_rev) {
  if ((wait && wait[0]) || !state || !state[0] || !std::strcmp(state, "unavailable")) return true;
  return !rev || std::strcmp(rev, own_rev) != 0;
}

// Whether an element shows the value of a tap area. The contract does not say which one does, so this goes by where the
// card puts them (its displayCompile): a label's area is centred on its value; a symbol's area covers the symbol, and its
// position bar is as wide as the symbol, at the nearest free place to 8 pixels under it, up to 120 pixels away.
enum class Shows : uint8_t { NO, MAYBE, SURE };
constexpr int TAP_LEAST = 48;        // the least side of a tap area
constexpr int VALUE_LINE[] = {18, 22, 30};  // a value's height by its size
constexpr int BAR_LEAST = 40, BAR_MOST = 72, BAR_UNDER = 8, BAR_REACH = 150, BAR_CLOSE = 24;

inline bool value_of(const Doc &doc, const Tap &t, const Slot &s) {
  if (s.kind != 'V') return false;
  // Twice the distance of the two centres. An area at the picture's edge was pushed in, so there it only holds the value.
  const int dx = std::abs(2 * s.x + s.w - 2 * t.x - t.w);
  const int dy = std::abs(2 * s.y + VALUE_LINE[s.size < 3 ? s.size : 2] - 2 - 2 * t.y - t.h);
  const bool side = t.x <= 0 || t.x + t.w >= doc.width, end = t.y <= 0 || t.y + t.h >= doc.height;
  return dx <= (side ? t.w : 4) && dy <= (end ? t.h : 6);
}

// How far a bar is from its first place under a tap area, squared and times four.
inline int bar_gap(const Tap &t, const Slot &s) {
  const int dx = 2 * s.x + s.w - 2 * t.x - t.w, dy = 2 * (s.y - t.y - t.h - BAR_UNDER);
  return dx * dx + dy * dy;
}
inline bool may_be_bar_of(const Tap &t, const Slot &s) {
  if (s.kind != 'P' || bar_gap(t, s) > 4 * BAR_REACH * BAR_REACH) return false;
  if (t.w <= TAP_LEAST) return s.w <= TAP_LEAST;
  return std::abs(s.w - (t.w < BAR_MOST ? t.w : BAR_MOST)) <= 1;
}

inline Shows shows_tap(const Doc &doc, int tap, int slot) {
  if (tap < 0 || tap >= doc.tap_count || slot < 0 || slot >= doc.slot_count) return Shows::NO;
  const Tap &t = doc.taps[tap];
  const Slot &s = doc.slots[slot];
  if (value_of(doc, t, s)) return Shows::SURE;
  if (!may_be_bar_of(t, s)) return Shows::NO;
  Shows out = bar_gap(t, s) <= 4 * BAR_CLOSE * BAR_CLOSE ? Shows::SURE : Shows::MAYBE;
  for (int i = 0; i < doc.slot_count; ++i) {
    if (value_of(doc, t, doc.slots[i])) return Shows::NO;  // a label's area, with no bar
    if (i != slot && may_be_bar_of(t, doc.slots[i])) out = Shows::MAYBE;
  }
  for (int i = 0; i < doc.tap_count; ++i)
    if (i != tap && bar_gap(doc.taps[i], s) <= bar_gap(t, s)) out = Shows::MAYBE;
  return out;
}

// Whether a text has `value` in it, as far as its decimals go ("21,5 °C", "22" for 21.5).
inline bool reads(const char *text, double value) {
  if (!std::isfinite(value)) return false;
  for (const char *c = text; *c;) {
    if (*c < '0' || *c > '9') {
      ++c;
      continue;
    }
    const bool minus = c > text && c[-1] == '-';
    double n = 0, unit = 1;
    for (; *c >= '0' && *c <= '9'; ++c) n = n * 10 + (*c - '0');
    if ((*c == '.' || *c == ',') && c[1] >= '0' && c[1] <= '9')
      for (++c; *c >= '0' && *c <= '9'; ++c) n += (*c - '0') * (unit /= 10);
    if (std::fabs((minus ? -n : n) - value) <= unit / 2 + 1e-9 * (1 + std::fabs(value))) return true;
  }
  return false;
}

// Whether to say that no change was seen after a tap that got no answer. A value that was set is only missed where the
// drawing surely shows it and it is not the one that shows, rounded, already. `value`: the number sent, NAN for none.
inline bool misses_answer(const Doc &doc, int tap, double value) {
  if (tap < 0 || tap >= doc.tap_count) return false;
  if (!doc.taps[tap].is_number && !doc.taps[tap].is_select) return true;
  bool sure = false;
  for (int i = 0; i < doc.slot_count; ++i) {
    if (shows_tap(doc, tap, i) != Shows::SURE) continue;
    if (reads(doc.slots[i].text, value)) return false;
    sure = true;
  }
  return sure;
}

// Whether the change from `a` to `b` can be the answer to a tap: a state, or a word (a pump's "On"). A measured number
// changes by itself all the time, so a number answers only where the value that was set may show (`own`).
inline bool answers_tap(const Slot &a, const Slot &b, bool own = false) {
  if (a.state != b.state) return true;
  if (!std::strcmp(a.text, b.text)) return false;
  if (own) return true;
  const char c = b.text[0] == '-' ? b.text[1] : b.text[0];
  return b.kind == 'A' || (b.kind == 'V' && (c < '0' || c > '9'));
}

// Whether an element looks different with the values of `b`.
inline bool differs(const Slot &a, const Slot &b) {
  return a.state != b.state || a.trend != b.trend || std::strcmp(a.text, b.text) != 0;
}

// Takes over what may change without a new `rev`: `doc` is the drawing that shows, `next` the same one with other
// values. `touch(i)` runs before and after each element that differs, `fit(i)` in between, with its new values; past
// `most` elements nothing is touched, and `all` says to draw everything again. `waiting`: the tap area that waits for its
// answer, -1 for none.
struct Change {
  int slots = 0;
  bool all = false;
  bool answered = false;  // one of them can be the answer to a tap
};
template <typename Touch, typename Fit>
Change take_values(Doc &doc, const Doc &next, int most, int waiting, Touch &&touch, Fit &&fit) {
  Change c;
  const bool set = waiting >= 0 && waiting < doc.tap_count && (doc.taps[waiting].is_number || doc.taps[waiting].is_select);
  // The bells' lists are no element's: taken also when no element looks different.
  std::memcpy(doc.alarm_lists, next.alarm_lists, sizeof(doc.alarm_lists));
  doc.alarm_active_at = next.alarm_active_at;
  for (int i = 0; i < doc.slot_count; ++i) c.slots += differs(doc.slots[i], next.slots[i]);
  c.all = c.slots > most;
  for (int i = 0; i < doc.slot_count && c.slots; ++i) {
    Slot &s = doc.slots[i];
    const Slot &n = next.slots[i];
    if (!differs(s, n)) continue;
    c.answered = c.answered || answers_tap(s, n, set && shows_tap(doc, waiting, i) != Shows::NO);
    if (!c.all) touch(i);
    s = n;
    fit(i);
    if (!c.all) touch(i);
  }
  return c;
}

// ---- Where the picture is ----

struct Rect {
  int x = 0, y = 0, w = 0, h = 0;
  constexpr bool empty() const { return w <= 0 || h <= 0; }
};
// The shown picture: its rectangle in the tile and its own size.
struct Mapping {
  Rect at;
  int pic_w = 1, pic_h = 1;
};

// A picture fitted whole and centred into a frame (Fit::CONTAIN).
constexpr Mapping contain(const Rect &frame, int pic_w, int pic_h) {
  Mapping m;
  if (pic_w <= 0 || pic_h <= 0 || frame.empty()) return m;
  m.pic_w = pic_w;
  m.pic_h = pic_h;
  if (int64_t(frame.w) * pic_h <= int64_t(frame.h) * pic_w) {
    m.at.w = frame.w;
    m.at.h = int((int64_t(pic_h) * frame.w + pic_w / 2) / pic_w);
  } else {
    m.at.h = frame.h;
    m.at.w = int((int64_t(pic_w) * frame.h + pic_h / 2) / pic_h);
  }
  m.at.x = frame.x + (frame.w - m.at.w) / 2;
  m.at.y = frame.y + (frame.h - m.at.h) / 2;
  return m;
}
constexpr bool same(const Mapping &a, const Mapping &b) {
  return a.at.x == b.at.x && a.at.y == b.at.y && a.at.w == b.at.w && a.at.h == b.at.h && a.pic_w == b.pic_w &&
         a.pic_h == b.pic_h;
}
constexpr int map_len(const Mapping &m, int v) { return int((int64_t(v) * m.at.w + m.pic_w / 2) / m.pic_w); }
constexpr int map_px(const Mapping &m, int v) { return m.at.x + map_len(m, v); }
constexpr int map_py(const Mapping &m, int v) { return m.at.y + int((int64_t(v) * m.at.h + m.pic_h / 2) / m.pic_h); }

// ---- Where the elements are ----

// Sizes in the screen's own pixels: a mark and a letter keep their size in millimetres on every glass.
struct Metrics {
  int line[3] = {16, 20, 28};  // the line heights of the three text sizes
  int mark = 12;               // a state mark's radius
  int mini = 7;                // the radius of the mark inside a value
  int arrow = 9;               // an arrow from its middle to its tip
  int bar = 8;                 // a position bar's height
  int pad = 4;                 // beside a value's text
  int badge = 10;              // the radius of the badge in the corner that says the picture is not current
};
// What a value's text takes: filled in when it changes (measuring is slow).
struct TextFit {
  int16_t width = 0;
  uint8_t font = 0;  // 0 to 2, at most the slot's size
  uint8_t arrow = 0;  // V: the trend arrow behind the text with the gap before it, 0 without one
};

constexpr bool state_known(char s) {
  for (const char *p = "-rxfwmuhcdi0oz"; *p; ++p)
    if (*p == s) return true;
  return false;
}
// A value carries a small mark in front of its text when its state says something.
constexpr bool value_marked(const Slot &s) { return s.kind == 'V' && s.state != '-'; }
// The card draws the plate under a value into the picture; only an alarm gets a ground and an edge of its own.
constexpr bool value_framed(const Slot &s) { return s.kind == 'V' && s.state == 'f'; }
// A trend arrow stands behind the text of a value that rises or falls.
constexpr bool trend_marked(const Slot &s) { return s.kind == 'V' && (s.trend == '+' || s.trend == '-'); }
constexpr int lead(const Slot &s, const Metrics &k) { return value_marked(s) ? 2 * k.mini + k.pad : 0; }

// The largest of the text sizes up to the slot's own in which the text fits its width. One that fits in none keeps the
// smallest and grows over the edge: a number that is cut reads as another number.
template <typename Measure> TextFit fit_text(const Slot &s, int room, const Metrics &k, Measure &&measure) {
  TextFit f;
  f.font = s.size > 2 ? 2 : s.size;
  for (;;) {
    f.width = static_cast<int16_t>(s.text[0] ? measure(s.text, f.font) : 0);
    if (!f.font || lead(s, k) + f.width <= room) return f;
    --f.font;
  }
}

// How wide the count beside a ringing bell is at most: three digits and a plus.
constexpr int BELL_COUNT_MOST = 999;
constexpr bool outside(const Mapping &m, const Slot &s) { return s.x > m.pic_w || s.y > m.pic_h; }

// What an element draws on at most, in the tile's pixels; empty when it shows nothing. A value stays within the tile.
inline Rect slot_rect(const Mapping &m, const Slot &s, const TextFit &f, const Metrics &k, int tile_w, int tile_h) {
  Rect r;
  if (outside(m, s)) return r;
  const int x = map_px(m, s.x), y = map_py(m, s.y);
  switch (s.kind) {
    case 'V': {
      if (!s.text[0] && s.state == '-') return r;
      const int gap = s.text[0] ? 0 : k.pad, content = lead(s, k) - (value_marked(s) ? gap : 0) + f.width;
      const int spare = map_len(m, s.w) - content;
      r.w = content + f.arrow + 2 * k.pad;  // the text is aligned without the arrow, so it stands still when that comes
      r.h = k.line[f.font > 2 ? 2 : f.font] + 2;
      r.x = x - k.pad + (s.opt == 'c' ? spare / 2 : s.opt == 'r' ? spare : 0);
      r.y = y - 1;
      if (r.x + r.w > tile_w) r.x = tile_w - r.w;
      if (r.y + r.h > tile_h) r.y = tile_h - r.h;
      if (r.x < 0) r.x = 0;
      if (r.y < 0) r.y = 0;
      return r;
    }
    case 'M':
      if (s.state == '-') return r;
      r = {x - k.mark, y - k.mark, 2 * k.mark + 1, 2 * k.mark + 1};
      return r;
    case 'P':
      // Within the picture's right edge, also at its least width: a bar that starts on the edge ends there.
      r = {x, y, map_len(m, s.w), k.bar};
      if (r.x + r.w > m.at.x + m.at.w) r.w = m.at.x + m.at.w - r.x;
      if (r.w < 2 * k.bar) r.w = 2 * k.bar;
      if (r.x + r.w > m.at.x + m.at.w) r.x = m.at.x + m.at.w - r.w;
      if (r.x < m.at.x) r.x = m.at.x;
      return r;
    case 'F':
      if (s.state != 'r') return r;
      r = {x - k.arrow, y - k.arrow, 2 * k.arrow + 1, 2 * k.arrow + 1};
      return r;
    case 'A':
      // The bell, and beside it the count when it rings.
      r = {x - k.mark, y - k.mark, 2 * k.mark + 1, 2 * k.mark + 1};
      if (whole(s.text, BELL_COUNT_MOST) > 0) r.w += f.width + 2 * k.pad;
      return r;
    default: return r;
  }
}

// The part of a position bar that is filled, 0 to `room`; -1 when the position is not known.
inline int bar_fill(const Slot &s, int room) {
  const int percent = s.state == 'u' ? -1 : whole(s.text, 100);
  if (percent < 0 || room < 0) return -1;
  const int px = (room * percent + 50) / 100;
  return percent > 0 && px < 1 ? (room > 0 ? 1 : 0) : percent < 100 && px >= room ? (room > 0 ? room - 1 : 0) : px;
}

// ---- Taps ----

// A tap area in the tile's pixels, at least `finger` wide and high around its middle.
inline Rect tap_rect(const Mapping &m, const Tap &t, int finger) {
  Rect r{map_px(m, t.x), map_py(m, t.y), 0, 0};
  r.w = map_px(m, t.x + t.w) - r.x;
  r.h = map_py(m, t.y + t.h) - r.y;
  if (r.w < finger) {
    r.x -= (finger - r.w) / 2;
    r.w = finger;
  }
  if (r.h < finger) {
    r.y -= (finger - r.h) / 2;
    r.h = finger;
  }
  return r;
}
// The index of the tap area under (x, y), -1 for none. Where areas overlap the one whose middle is nearest.
inline int hit_tap(const Doc &doc, const Mapping &m, int x, int y, int finger) {
  if (doc.issue != Issue::NONE || m.at.empty() || x < 0 || y < 0) return -1;
  int best = -1;
  int64_t nearest = 0;
  for (int i = 0; i < doc.tap_count && i < MAX_TAPS; ++i) {
    const Tap &t = doc.taps[i];
    if (t.x >= doc.width || t.y >= doc.height || !t.w || !t.h) continue;
    const Rect r = tap_rect(m, t, finger);
    if (x < r.x || y < r.y || x >= r.x + r.w || y >= r.y + r.h) continue;
    const int64_t dx = 2 * int64_t(x) - (2 * r.x + r.w), dy = 2 * int64_t(y) - (2 * r.y + r.h);
    const int64_t away = dx * dx + dy * dy;
    if (best >= 0 && away >= nearest) continue;
    best = i;
    nearest = away;
  }
  return best;
}

// ---- The state marks ----

// A mark is a badge with a sign. Each state has a sign of its own, so it is read without its colour too.
enum class Badge : uint8_t { CIRCLE, SQUARE, TRIANGLE };
enum class Hue : uint8_t { OFF, ACCENT, BUSY, ALERT, GOOD, HOLLOW };  // HOLLOW: an outline on the card's colour
// TRI: three corners. RECT: two corners, filled. LINE: from a,b to c,d. DISC: centre a,b, radius c. ARC: centre a,b,
// radius c, from d*3 to e*3 degrees (LVGL's: 0 right, 90 down, clockwise). In units of a 16th of the mark's radius.
enum class Op : uint8_t { TRI, RECT, LINE, DISC, ARC };
struct Prim {
  Op op;
  int8_t a, b, c, d, e, f;
};
struct Mark {
  char state;
  Badge badge;
  Hue hue;
  const Prim *prims;
  uint8_t count;
  const char *text;  // a sign that is a letter, else nullptr
};

inline constexpr Prim RUNNING[] = {{Op::TRI, -5, -8, -5, 8, 9, 0}};
inline constexpr Prim STOPPED[] = {{Op::RECT, -6, -6, 6, 6, 0, 0}};
inline constexpr Prim FAULT[] = {{Op::RECT, -2, -11, 2, 3, 0, 0}, {Op::RECT, -2, 7, 2, 11, 0, 0}};
inline constexpr Prim WARNING[] = {{Op::RECT, -2, -6, 2, 3, 0, 0}, {Op::RECT, -2, 6, 2, 9, 0, 0}};
// The same for the small mark beside a value, in dark ink: a thicker stroke would run together there.
inline constexpr Prim WARNING_MINI[] = {{Op::RECT, -1, -5, 1, 4, 0, 0}, {Op::RECT, -1, 9, 1, 11, 0, 0}};
// A hand: three fingers, the palm and the thumb.
inline constexpr Prim MANUAL[] = {{Op::RECT, -6, -9, -3, 2, 0, 0}, {Op::RECT, -1, -11, 2, 2, 0, 0},
                                  {Op::RECT, 4, -9, 7, 2, 0, 0},   {Op::RECT, -6, 2, 7, 10, 0, 0},
                                  {Op::TRI, -6, 9, -6, 3, -12, 0}};
inline constexpr Prim HEATING[] = {{Op::DISC, 0, 4, 7, 0, 0, 0}, {Op::TRI, -6, 1, 6, 1, 1, -12}};
inline constexpr Prim COOLING[] = {{Op::LINE, 0, -10, 0, 10, 0, 0}, {Op::LINE, -9, -5, 9, 5, 0, 0},
                                   {Op::LINE, -9, 5, 9, -5, 0, 0}};
// Half a flake that drips.
inline constexpr Prim DEFROST[] = {{Op::LINE, 0, -11, 0, 0, 0, 0},  {Op::LINE, -9, -8, 0, 0, 0, 0},
                                   {Op::LINE, 9, -8, 0, 0, 0, 0},   {Op::DISC, -6, 7, 2, 0, 0, 0},
                                   {Op::DISC, 6, 7, 2, 0, 0, 0},    {Op::DISC, 0, 10, 2, 0, 0, 0}};
inline constexpr Prim IDLE[] = {{Op::RECT, -6, -7, -2, 7, 0, 0}, {Op::RECT, 2, -7, 6, 7, 0, 0}};
inline constexpr Prim POWER_OFF[] = {{Op::ARC, 0, 1, 8, 102, 78, 0}, {Op::LINE, 0, -10, 0, -1, 0, 0}};
// A valve: its two halves, empty while it lets through, filled while it is shut.
inline constexpr Prim VALVE_OPEN[] = {{Op::LINE, -10, -7, -10, 7, 0, 0}, {Op::LINE, -10, -7, 10, 7, 0, 0},
                                      {Op::LINE, -10, 7, 10, -7, 0, 0},  {Op::LINE, 10, -7, 10, 7, 0, 0}};
inline constexpr Prim VALVE_SHUT[] = {{Op::TRI, -11, -8, -11, 8, 0, 0}, {Op::TRI, 11, -8, 11, 8, 0, 0}};
inline constexpr Prim BELL[] = {{Op::DISC, 0, -3, 6, 0, 0, 0}, {Op::RECT, -6, -3, 6, 4, 0, 0},
                                {Op::RECT, -9, 4, 9, 7, 0, 0}, {Op::DISC, 0, 9, 2, 0, 0, 0}};

template <int N> constexpr Mark mark_of(char state, Badge badge, Hue hue, const Prim (&prims)[N]) {
  return {state, badge, hue, prims, N, nullptr};
}
inline constexpr Mark MARKS[] = {
    mark_of('r', Badge::CIRCLE, Hue::GOOD, RUNNING),
    mark_of('x', Badge::CIRCLE, Hue::OFF, STOPPED),
    mark_of('f', Badge::SQUARE, Hue::ALERT, FAULT),
    mark_of('w', Badge::TRIANGLE, Hue::BUSY, WARNING),
    mark_of('m', Badge::SQUARE, Hue::ACCENT, MANUAL),
    {'u', Badge::CIRCLE, Hue::HOLLOW, nullptr, 0, "?"},
    mark_of('h', Badge::CIRCLE, Hue::BUSY, HEATING),
    mark_of('c', Badge::CIRCLE, Hue::ACCENT, COOLING),
    mark_of('d', Badge::CIRCLE, Hue::ACCENT, DEFROST),
    mark_of('i', Badge::CIRCLE, Hue::OFF, IDLE),
    mark_of('0', Badge::CIRCLE, Hue::HOLLOW, POWER_OFF),
    mark_of('o', Badge::SQUARE, Hue::GOOD, VALVE_OPEN),
    mark_of('z', Badge::SQUARE, Hue::OFF, VALVE_SHUT),
};
inline constexpr int MARK_COUNT = sizeof(MARKS) / sizeof(MARKS[0]);
inline constexpr Mark BELL_QUIET = mark_of('A', Badge::CIRCLE, Hue::HOLLOW, BELL);
inline constexpr Mark BELL_RINGS = mark_of('A', Badge::SQUARE, Hue::ALERT, BELL);

inline constexpr Mark MINI_WARNING = mark_of('w', Badge::TRIANGLE, Hue::BUSY, WARNING_MINI);

// The badges of a picture that is not current (Lag): hollow, so they stay quiet beside the state marks, and each of its
// own shape. A clock: the picture is older than the values. A frame with a picture struck through: there is none.
inline constexpr Prim CLOCK_SIGN[] = {{Op::DISC, 0, 0, 2, 0, 0, 0}, {Op::LINE, 0, 0, 0, -9, 0, 0}, {Op::LINE, 0, 0, 7, 4, 0, 0}};
inline constexpr Prim NO_PICTURE_SIGN[] = {{Op::TRI, -10, 8, -3, -3, 4, 8}, {Op::DISC, 6, -5, 2, 0, 0, 0},
                                           {Op::LINE, -10, 10, 10, -10, 0, 0}};
inline constexpr Mark LAG_OLD = mark_of('-', Badge::CIRCLE, Hue::HOLLOW, CLOCK_SIGN);
inline constexpr Mark LAG_NONE = mark_of('-', Badge::SQUARE, Hue::HOLLOW, NO_PICTURE_SIGN);

// The mark of a state; nullptr for '-'. A character the contract does not name is shown as not known, never as nothing.
inline const Mark *mark_for(char state) {
  if (state == '-') return nullptr;
  const Mark *unknown = nullptr;
  for (const Mark &m : MARKS) {
    if (m.state == state) return &m;
    if (m.state == 'u') unknown = &m;
  }
  return unknown;
}

// A 16th of `radius`, rounded, for a number of a Prim.
constexpr int unit_px(int v, int radius) { return (v * radius + (v < 0 ? -8 : 8)) / 16; }

// ---- Whether the picture is current ----

// How long a picture may be on its way before the view says so: the app asks again by itself (a slow host), and the
// answer to the address before may come after the new one was asked for. Within it nothing flashes up.
static constexpr uint32_t PICTURE_GRACE_MS = 10000;

// What may be out of date on the glass while the values are drawn (docs/DISPLAY.md 7). A message instead of the drawing
// (an entity that is unavailable, no data) leaves no old picture and no old value behind, so it needs none of these.
enum class Lag : uint8_t {
  NONE,
  OLD_PICTURE,  // the picture shows the state colours of an older version (`p`): the new one has not come in time
  NO_PICTURE,   // no picture came at all: the values stand on the card's colour
};
struct Freshness {
  bool drawn = false;     // the description is drawn, no message instead
  bool place = false;     // the screen shows pictures and the view has a place for one
  bool missing = false;   // the app said there is no picture, or it failed (said after the grace period)
  bool behind = false;    // the picture on the glass is of another version than the data's
  uint32_t behind_ms = 0; // for how long: from the first newer version, not from the last one asked for
};
constexpr Lag lag_of(const Freshness &f) {
  if (!f.drawn || !f.place) return Lag::NONE;
  if (f.missing) return Lag::NO_PICTURE;
  return f.behind && f.behind_ms >= PICTURE_GRACE_MS ? Lag::OLD_PICTURE : Lag::NONE;
}

// The badge in the tile's top right corner, `inset` from its edges, for a badge of radius `r`.
constexpr Rect lag_rect(int tile_w, int r, int inset) { return {tile_w - inset - (2 * r + 1), inset, 2 * r + 1, 2 * r + 1}; }
// Its badge; nullptr for none.
inline const Mark *lag_mark(Lag lag) {
  return lag == Lag::OLD_PICTURE ? &LAG_OLD : lag == Lag::NO_PICTURE ? &LAG_NONE : nullptr;
}

// ---- Changes on the glass ----

// LVGL keeps 32 changed areas of a screen and draws the whole glass when there are more. Above this many changed
// elements the layer is redrawn as one area.
static constexpr int MOST_AREAS = 12;

// ---- Popups ----

// How high a popup's first row is: its title, and the round close key beside it. What takes the popup's whole width
// starts below it, so no key lies over the close key.
constexpr int head_height(int title_line, int close_key) { return title_line > close_key ? title_line : close_key; }

// The keys of an option picker: two columns, as high as `want_h` or as the room allows.
struct OptionGrid {
  int top = 0, gap = 0, key_w = 0, key_h = 0;
  static constexpr int COLUMNS = 2;
  constexpr Rect key(int i) const {
    return {(i % COLUMNS) * (key_w + gap), top + (i / COLUMNS) * (key_h + gap), key_w, key_h};
  }
};
inline OptionGrid option_grid(int count, int width, int height, int top, int gap, int tight_gap, int want_h, int least_h) {
  OptionGrid g;
  const int rows = (count + OptionGrid::COLUMNS - 1) / OptionGrid::COLUMNS, room = height - top;
  g.top = top;
  g.gap = rows > 4 && room > 0 ? tight_gap : gap;
  g.key_w = (width - g.gap) / OptionGrid::COLUMNS;
  g.key_h = want_h;
  if (room > 0 && rows > 0) {
    const int fit = (room - (rows - 1) * g.gap) / rows;
    if (fit < g.key_h) g.key_h = fit > 0 ? fit : least_h;
  }
  return g;
}

// How many lines `name` takes at `width`: it wraps between words, and a word wider than a line is broken. Never fewer
// than the label needs. Writes a NUL into `name` while it measures, and puts back what was there.
template <typename Measure> int wrapped_lines(char *name, int width, Measure &&measure) {
  if (width < 1) return 1;
  int lines = 1;
  char *line = name, *space = nullptr;
  for (char *p = name;; ++p) {
    if (*p && *p != ' ') continue;
    const char end = *p;
    *p = '\0';
    int w = measure(line);
    if (w > width && space) {
      ++lines;
      line = space + 1;
      w = measure(line);
    }
    *p = end;
    space = p;
    if (w > width) {
      lines += (w - 1) / width;
      if (end) ++lines;
      line = p + 1;
      space = nullptr;
    }
    if (!end) return lines;
  }
}
// How many lines a list of names (one per line, from `text` to `end`) takes at `width`.
template <typename Measure> int list_lines(const char *text, const char *end, int width, Measure &&measure) {
  int lines = 0;
  for (const char *from = text; from < end;) {
    const char *to = from;
    while (to < end && *to != '\n') ++to;
    char name[NAME_BYTES];
    copy_text(name, sizeof(name), from, to);
    lines += wrapped_lines(name, width, measure);
    from = to < end ? to + 1 : to;
  }
  return lines;
}
// The height of such a list: all of it, or as many whole lines as `room` has (the label ends the last one with dots).
constexpr int list_height(int lines, int line, int room) {
  if (line < 1) return 0;
  const int fit = room / line < 1 ? 1 : room / line;
  return (lines < 1 ? 1 : lines > fit ? fit : lines) * line;
}

// Where an alarm list stands: in one column beside the close key, or, when it is too long for the room, in two below it.
struct ListLayout {
  int columns = 1;
  int split = 0;  // where in the text the second column starts (its first name); the text's length without one
  int top = 0, width = 0, step = 0;  // a column's place and width, and from one column to the next
  int height[2] = {};
  int lines = 0, shown = 0;  // of all columns; fewer shown: a column ends with dots
  bool whole() const { return shown >= lines; }
};
template <typename Measure>
ListLayout list_layout(const char *text, int width, int height, int key, int corner, int title, int gap, int line,
                       Measure &&measure) {
  const char *end = text + std::strlen(text);
  auto column = [&](ListLayout &l, int i, const char *from, const char *to) {
    const int lines = list_lines(from, to, l.width, measure);
    l.height[i] = list_height(lines, line, height - l.top);
    l.lines += lines;
    const int room = line > 0 ? l.height[i] / line : 0;
    l.shown += lines < room ? lines : room;
  };
  ListLayout one;
  one.split = static_cast<int>(end - text);
  one.top = title + gap;
  one.width = width - corner;
  column(one, 0, text, end);
  int names = one.split ? 1 : 0;
  for (const char *p = text; p < end; ++p) names += *p == '\n';
  if (one.whole() || names < 2) return one;
  const char *second = text;
  for (int n = (names + 1) / 2; n > 0; ++second) n -= *second == '\n';
  ListLayout two;
  two.columns = 2;
  two.split = static_cast<int>(second - text);
  two.top = head_height(title, key) + gap;
  two.width = (width - gap) / 2;
  two.step = two.width + gap;
  column(two, 0, text, second - 1);
  column(two, 1, second, end);
  // Where neither shows all of it, the one that shows more.
  return two.whole() || two.shown * one.lines > one.shown * two.lines ? two : one;
}

// ---- Asking for history ----

// When a trend popup asks. The integration answers one request per value in 2 seconds, whatever its span, and refuses the
// rest (`too_often`). So a new span waits for its turn, and only the last one chosen is asked for. The Tessera app hands
// on a refusal without its code, so one of an unknown kind is tried once more; one that says too_often a few times.
struct HistoryPace {
  static constexpr uint32_t GAP_MS = 2250;  // the 2 seconds, and room for a message that travels faster than the last
  static constexpr int TRIES = 5;
  uint32_t asked_ms = 0;
  bool asked = false;   // something was asked at asked_ms
  bool wanted = false;  // a request is to go out
  int refusals = 0;

  void want() {
    wanted = true;
    refusals = 0;
  }
  bool due(uint32_t now) const { return wanted && (!asked || now - asked_ms >= GAP_MS); }
  void sent(uint32_t now) {
    wanted = false;
    asked = true;
    asked_ms = now;
  }
  // True when it is asked again in its turn, so there is nothing to say yet.
  bool refused(const char *error) {
    const bool too_often = error && std::strstr(error, "too_often");
    if (++refusals > (too_often ? TRIES : 1)) return false;
    return wanted = true;
  }
};

// ---- Number setpoint stepping and formatting (#57) ----

// A number of an answer as it was written. ArduinoJson keeps a fraction of up to 7 digits as a float, so 21.3 comes as
// 21.300001144 and 0.1 as 0.10000000149; this is the shortest decimal that near. A double of its own stays as it is.
inline double clean_number(double v) {
  if (!std::isfinite(v) || std::fabs(v) > 3e38 || v == std::floor(v) || static_cast<double>(static_cast<float>(v)) != v) return v;
  for (int digits = 1; digits <= 7; ++digits) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.*g", digits, v);
    const double near = std::strtod(text, nullptr);
    if (std::fabs(near - v) <= 1.7e-7 * std::fabs(v)) return near;
  }
  return v;
}

// The decimal sign of an answer's `decimal`: a comma, or a point for anything else and for none.
inline char decimal_sign(const char *decimal) { return decimal && !std::strcmp(decimal, ",") ? ',' : '.'; }

// Decimal places needed to represent `step` cleanly (0..MAX_NUMBER_DECIMALS).
static constexpr int MAX_NUMBER_DECIMALS = 9;

inline int number_decimals(double step) {
  if (!std::isfinite(step) || step <= 0.0) return 0;
  double p10 = 1.0;
  for (int d = 0; d < MAX_NUMBER_DECIMALS; ++d) {
    const double s = step * p10;
    const double r = std::round(s);
    const double tol = std::fmax(1e-10, 4.0 * std::numeric_limits<double>::epsilon() * r);
    if (r >= 1.0 && std::fabs(s - r) <= tol) return d;
    p10 *= 10.0;
  }
  return MAX_NUMBER_DECIMALS;
}

// Decimal places for displaying `val` given `step`: at least `number_decimals(step)`,
// widened up to MAX_NUMBER_DECIMALS so off-grid initial values stay exact on screen.
inline int format_decimals(double val, double step) {
  const int base = number_decimals(step);
  if (!std::isfinite(val)) return base;
  const double av = std::fabs(val);
  double p10 = 1.0;
  for (int i = 0; i < base; ++i) p10 *= 10.0;
  for (int d = base; d < MAX_NUMBER_DECIMALS; ++d) {
    const double s = av * p10;
    if (!std::isfinite(s)) return d;
    const double r = std::round(s);
    const double tol = std::fmax(1e-10, 4.0 * std::numeric_limits<double>::epsilon() * std::fmax(1.0, r));
    if (std::fabs(s - r) <= tol) return d;
    p10 *= 10.0;
  }
  return MAX_NUMBER_DECIMALS;
}

// Steps `current` by `dir` grid steps from `min_v`, clamped to [min_v, max_v].
// With `dir == 0`, clamps without snapping off-grid values to the step grid.
inline double step_number(double current, int dir, double min_v, double max_v, double step) {
  if (!std::isfinite(min_v) || !std::isfinite(max_v) || max_v < min_v) return 0.0;
  const double st = (std::isfinite(step) && step > 0.0) ? step : 1.0;
  double cur = std::isfinite(current) ? current : min_v;
  if (cur < min_v) cur = min_v;
  if (cur > max_v) cur = max_v;
  if (dir == 0) {
    if (cur == 0.0) cur = 0.0;  // avoid -0.0
    return cur;
  }
  double v = cur;
  const double q = (cur - min_v) / st;
  if (!std::isfinite(q)) {
    v = dir > 0 ? max_v : min_v;
  } else {
    const double eps = std::fmin(0.25, std::fmax(1e-9, 8.0 * std::numeric_limits<double>::epsilon() * std::fabs(q)));
    const double idx = (dir > 0 ? std::floor(q + eps) : std::ceil(q - eps)) + static_cast<double>(dir);
    v = min_v + idx * st;
  }
  if (v < min_v) v = min_v;
  if (v > max_v) v = max_v;
  const int dec = number_decimals(st);
  double p10 = 1.0;
  for (int i = 0; i < dec; ++i) p10 *= 10.0;
  if (st * p10 >= 0.5 && std::fabs(v) < 4.5e15 / p10) {
    v = std::round(v * p10) / p10;
    if (v < min_v) v = min_v;
    if (v > max_v) v = max_v;
  }
  if (dir > 0 && cur < max_v && v <= cur) {
    v = cur + static_cast<double>(dir) * st;
    if (v <= cur) v = std::nextafter(cur, max_v);
    if (v > max_v) v = max_v;
  } else if (dir < 0 && cur > min_v && v >= cur) {
    v = cur + static_cast<double>(dir) * st;
    if (v >= cur) v = std::nextafter(cur, min_v);
    if (v < min_v) v = min_v;
  }
  if (v == 0.0) v = 0.0;  // avoid -0.0
  return v;
}

// `val` with `dec` decimals and its unit, cut at a character's end. Only the number takes the decimal sign.
inline void write_number(double val, int dec, const char *unit, char sign, char *out, size_t out_sz) {
  if (!out || !out_sz) return;
  if (!std::isfinite(val)) {
    out[0] = '\0';
    return;
  }
  if (val == 0.0) val = 0.0;  // avoid "-0"
  const int n = std::fabs(val) >= 1e18 ? std::snprintf(out, out_sz, "%.6g", val)
                                       : std::snprintf(out, out_sz, "%.*f", dec, val);
  if (n < 0) {
    out[0] = '\0';
    return;
  }
  if (char *point = std::strchr(out, '.')) *point = sign;
  const size_t num_len = static_cast<size_t>(n);
  if (num_len >= out_sz || !unit || !unit[0]) return;
  const size_t rem = out_sz - num_len;
  if (rem <= 2) return;
  out[num_len] = ' ';
  copy_text(out + num_len + 1, rem - 1, unit);
  if (out[num_len + 1] == '\0') out[num_len] = '\0';
}

inline void format_number(double val, double step, const char *unit, char *out, size_t out_sz, char sign = '.') {
  write_number(val, format_decimals(val, step), unit, sign, out, out_sz);
}

// The least and the greatest value of a trend, both with the fewest decimals (0 to 6) that show them as they came.
inline void format_extremes(double min_v, double max_v, const char *unit, char sign, char *out, size_t out_sz) {
  if (!out || !out_sz) return;
  const int a = format_decimals(min_v, 1.0), b = format_decimals(max_v, 1.0);
  const int most = a > b ? a : b, dec = most < 6 ? most : 6;
  char lo[96], hi[96], text[224];
  write_number(min_v, dec, unit, sign, lo, sizeof(lo));
  write_number(max_v, dec, unit, sign, hi, sizeof(hi));
  std::snprintf(text, sizeof(text), "min %s  /  max %s", lo, hi);
  copy_text(out, out_sz, text);
}

// Formats `min_v .. max_v [unit]` into `out` with UTF-8-safe truncation.
inline void format_number_range(double min_v, double max_v, double step, const char *unit, char *out, size_t out_sz,
                                char sign = '.') {
  if (!out || !out_sz) return;
  if (!std::isfinite(min_v) || !std::isfinite(max_v)) {
    out[0] = '\0';
    return;
  }
  char lo[48], hi[64];
  format_number(min_v, step, "", lo, sizeof(lo), sign);
  format_number(max_v, step, unit, hi, sizeof(hi), sign);
  const int n = std::snprintf(out, out_sz, "%s .. ", lo);
  if (n < 0) {
    out[0] = '\0';
    return;
  }
  const size_t prefix = static_cast<size_t>(n);
  if (prefix >= out_sz) return;
  copy_text(out + prefix, out_sz - prefix, hi);
}

// ---- The tile's memory price ----

// Tessera's figures (a label 100 B, a block 80 B) and what they do not cover, for a 32-bit chip. Every element is drawn by
// one callback of one object: a label for each of 120 values would cost 21 600 B, more than a tile may have.
static constexpr int LABEL_PRICE = 100, BLOCK_PRICE = 80, EVENT_PRICE = 32, IMAGE_PRICE = 120;
static constexpr int PLACE_PRICE = 80 + 64;   // the core's record of a picture's place and its address
static constexpr int WORDS_PRICE = 2 * 320;   // the longest message and the longest line of the strip, in UTF-8
inline constexpr int lvgl_bytes() {
  return 3 * BLOCK_PRICE /* the place, the layer, the strip */ + EVENT_PRICE + IMAGE_PRICE + PLACE_PRICE +
         3 * LABEL_PRICE /* size, message, strip */ + WORDS_PRICE;
}
// The view's members: the description, a TextFit for each element, and its pointers, numbers and flags.
inline constexpr int member_bytes() { return int(sizeof(Doc)) + MAX_SLOTS * int(sizeof(TextFit)) + 384; }
inline constexpr int estimated_bytes() { return lvgl_bytes() + member_bytes(); }

}  // namespace display
}  // namespace hvac_drawer
