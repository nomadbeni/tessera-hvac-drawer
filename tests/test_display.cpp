// Unit tests for components/hvac_drawer/hvac_display.h (no ESPHome, no LVGL): the attributes of docs/DISPLAY.md.
// Build: g++ -std=c++17 -Wall -Wextra -Werror tests/test_display.cpp -o test_display
// Run from the repository root (it reads the manifest, the translations and the code).

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits>
#include <memory>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "../components/hvac_drawer/hvac_display.h"
#include "card_layouts.h"

using namespace hvac_drawer::display;

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                \
  do {                                                             \
    ++g_checks;                                                    \
    if (!(cond)) {                                                 \
      ++g_failures;                                                \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
    }                                                              \
  } while (0)

// ---- Building attributes as the integration does ----

static std::string nn(int v) {
  const char *digits = "0123456789abcdefghijklmnopqrstuvwxyz";
  return {digits[v / 36], digits[v % 36]};
}

// Pieces of at most 48 bytes that cut no UTF-8 character.
static std::vector<std::string> chunks(const std::string &text) {
  std::vector<std::string> out;
  for (size_t at = 0; at < text.size();) {
    size_t end = at + PIECE_BYTES;
    if (end >= text.size()) end = text.size();
    else while ((static_cast<uint8_t>(text[end]) & 0xC0) == 0x80) --end;
    out.push_back(text.substr(at, end - at));
    at = end;
  }
  return out;
}

struct Attributes {
  bool chosen = true;
  const char *wait = nullptr;
  const char *state = "2026-12-20T10:00:00+00:00";
  bool has_fmt = true;
  int fmt = 1;
  const char *p = nullptr;
  std::string rev = "0123abcd", alt = "image.hvac_kazanhaz_vilagos";
  int n = 0;
  std::vector<std::string> d, v, s;
  std::vector<std::string> t, an, a;  // fmt 3, optional

  // Loads with a scratch and a Doc of exactly the sizes the tile has, so a sanitizer sees any step beside them.
  std::unique_ptr<Doc> load_doc() const {
    std::unique_ptr<Doc> doc(new Doc());
    load_into(*doc);
    return doc;
  }
  // The same into a Doc that may hold an earlier drawing.
  void load_into(Doc &doc) const {
    auto pieces = [](const std::vector<std::string> &list) {
      std::vector<const char *> out;
      for (const auto &p : list) out.push_back(p.c_str());
      return out;
    };
    const auto pd = pieces(d), pv = pieces(v), ps = pieces(s), pt = pieces(t), pan = pieces(an), pa = pieces(a);
    Input in;
    in.chosen = chosen;
    in.wait = wait;
    in.state = state;
    in.has_fmt = has_fmt;
    in.fmt = fmt;
    in.rev = rev.c_str();
    in.p = p;
    in.alt = alt.c_str();
    in.has_n = true;
    in.n = n;
    in.d = pd.data();
    in.v = pv.data();
    in.s = ps.data();
    in.d_count = static_cast<int>(pd.size());
    in.v_count = static_cast<int>(pv.size());
    in.s_count = static_cast<int>(ps.size());
    in.t = pt.data();
    in.an = pan.data();
    in.a = pa.data();
    in.t_count = static_cast<int>(pt.size());
    in.an_count = static_cast<int>(pan.size());
    in.a_count = static_cast<int>(pa.size());
    std::unique_ptr<char[]> scratch(new char[V_BYTES]);
    const Issue issue = load(in, scratch.get(), V_BYTES, doc);
    CHECK(issue == doc.issue);
  }
  Issue issue() const { return load_doc()->issue; }
};

static Attributes make(const std::string &d, int n, const std::string &v, const std::string &s) {
  Attributes a;
  a.n = n;
  a.d = chunks(d);
  a.v = chunks(v);
  a.s = chunks(s);
  return a;
}

// One element of each kind and two tap areas, on a 1228x685 picture.
static Attributes sample() {
  return make("1" + nn(1228) + nn(685) + "V" + nn(100) + nn(50) + nn(90) + "1l" + "M" + nn(300) + nn(200) + "P" + nn(10) +
                  nn(20) + nn(60) + "F" + nn(1227) + nn(71) + "w" + "A" + nn(600) + nn(400) + "T" + nn(280) + nn(180) + nn(48) +
                  nn(48) + "1" + "T" + nn(320) + nn(180) + nn(60) + nn(60) + "0",
              5, "48,6 °C||35||2", "-r-rf");
}

static std::string read_file(const char *path) {
  std::ifstream f(path, std::ios::binary);
  std::stringstream s;
  s << f.rdbuf();
  return s.str();
}

// ---- Tests ----

static void test_sample() {
  const auto doc = sample().load_doc();
  CHECK(doc->issue == Issue::NONE);
  CHECK(doc->width == 1228 && doc->height == 685);
  CHECK(doc->slot_count == 5 && doc->tap_count == 2);
  const Slot *s = doc->slots;
  CHECK(s[0].kind == 'V' && s[0].x == 100 && s[0].y == 50 && s[0].w == 90 && s[0].size == 1 && s[0].opt == 'l');
  CHECK(!std::strcmp(s[0].text, "48,6 °C") && s[0].state == '-');
  CHECK(s[1].kind == 'M' && s[1].x == 300 && s[1].state == 'r' && !s[1].text[0]);
  CHECK(s[2].kind == 'P' && s[2].w == 60 && !std::strcmp(s[2].text, "35"));
  CHECK(s[3].kind == 'F' && s[3].x == 1227 && s[3].opt == 'w');
  CHECK(s[4].kind == 'A' && !std::strcmp(s[4].text, "2") && s[4].state == 'f');
  CHECK(doc->taps[0].confirm && !doc->taps[1].confirm && doc->taps[1].x == 320 && doc->taps[1].h == 60);
  CHECK(!std::strcmp(doc->rev, "0123abcd"));

  char url[ENTITY_BYTES + 40];
  CHECK(picture_url(*doc, "image.hvac_kazanhaz", true, url, sizeof(url)));
  CHECK(!std::strcmp(url, "/api/image_proxy/image.hvac_kazanhaz?v=0123abcd"));
  CHECK(picture_url(*doc, "image.hvac_kazanhaz", false, url, sizeof(url)));
  CHECK(!std::strcmp(url, "/api/image_proxy/image.hvac_kazanhaz_vilagos?v=0123abcd"));
  CHECK(!picture_url(*doc, "image.a/../b", true, url, sizeof(url)) && !url[0]);
  char tiny[20];
  CHECK(!picture_url(*doc, "image.hvac_kazanhaz", true, tiny, sizeof(tiny)) && !tiny[0]);

  // State colours: the address follows `p`, the drawing (taps) still `rev`; in fmt 1 a stray `p` says nothing.
  {
    Attributes a = sample();
    a.p = "89abcdef";
    CHECK(!std::strcmp(a.load_doc()->pic, "0123abcd"));
    a.fmt = 2;
    const auto one = a.load_doc();
    CHECK(picture_url(*one, "image.hvac_kazanhaz", true, url, sizeof(url)));
    CHECK(!std::strcmp(url, "/api/image_proxy/image.hvac_kazanhaz?v=89abcdef"));
    CHECK(picture_url(*one, "image.hvac_kazanhaz", false, url, sizeof(url)));
    CHECK(!std::strcmp(url, "/api/image_proxy/image.hvac_kazanhaz_vilagos?v=89abcdef"));
    CHECK(same_drawing(*one, "image.hvac_kazanhaz", "image.hvac_kazanhaz", "0123abcd"));
    CHECK(same_layout(*one, *sample().load_doc()));
  }

  // Without a light picture the dark one shows in both looks; so it does when `alt` is no entity.
  for (const char *alt : {"", "image", "image.x?y", "image..x", ".x", "x."}) {
    Attributes a = sample();
    a.alt = alt;
    const auto one = a.load_doc();
    CHECK(one->issue == Issue::NONE && !one->alt[0]);
    // Also in a Doc that held a drawing with a light picture.
    Doc reused;
    sample().load_into(reused);
    CHECK(reused.issue == Issue::NONE && reused.alt[0]);
    a.load_into(reused);
    CHECK(reused.issue == Issue::NONE && !reused.alt[0]);
    CHECK(picture_url(*one, "image.hvac_kazanhaz", false, url, sizeof(url)) && std::strstr(url, "hvac_kazanhaz?v="));
  }
}

static void test_issues() {
  auto with = [](auto change) {
    Attributes a = sample();
    change(a);
    return a.issue();
  };
  CHECK(with([](Attributes &a) { a.chosen = false; }) == Issue::NO_ENTITY);
  CHECK(with([](Attributes &a) { a.state = nullptr; }) == Issue::WAITING);
  CHECK(with([](Attributes &a) { a.wait = "asking"; }) == Issue::WAITING);
  CHECK(with([](Attributes &a) { a.wait = "too_large"; }) == Issue::TOO_LARGE);
  CHECK(with([](Attributes &a) { a.wait = "wrong_entity"; }) == Issue::NOT_OURS);
  CHECK(with([](Attributes &a) { a.state = "unavailable"; }) == Issue::UNAVAILABLE);
  CHECK(with([](Attributes &a) { a.state = "unknown"; a.has_fmt = false; }) == Issue::UNAVAILABLE);
  CHECK(with([](Attributes &a) { a.state = "unknown"; }) == Issue::NONE);
  CHECK(with([](Attributes &a) { a.has_fmt = false; }) == Issue::NOT_OURS);
  CHECK(with([](Attributes &a) { a.fmt = 4; }) == Issue::UNKNOWN_FMT);
  CHECK(with([](Attributes &a) { a.fmt = -1; }) == Issue::UNKNOWN_FMT);
  // An unknown format is told before anything else of it is judged.
  CHECK(with([](Attributes &a) { a.fmt = 4; a.d = {"?"}; a.rev = ""; }) == Issue::UNKNOWN_FMT);
  CHECK(with([](Attributes &a) { a.fmt = 0; }) == Issue::UNKNOWN_FMT);
  // With state colours the picture has a version of its own.
  CHECK(with([](Attributes &a) { a.fmt = 2; a.p = "89abcdef"; }) == Issue::NONE);
  for (const char *p : {static_cast<const char *>(nullptr), "", "0123abc", "0123ABCD", "0123abc&"})
    CHECK(with([p](Attributes &a) { a.fmt = 2; a.p = p; }) == Issue::BAD_REV);
  for (const char *rev : {"", "0123abc", "0123abcde", "0123ABCD", "0123abc/", "../../.."})
    CHECK(with([rev](Attributes &a) { a.rev = rev; }) == Issue::BAD_REV);
  for (int n : {-1, 0, 4, 6, 121, 1 << 30}) CHECK(with([n](Attributes &a) { a.n = n; }) == Issue::COUNT);
  CHECK(with([](Attributes &a) { a.v = {"48,6 °C||35|"}; }) == Issue::COUNT);
  CHECK(with([](Attributes &a) { a.v = {"48,6 °C||35||2|"}; }) == Issue::COUNT);
  CHECK(with([](Attributes &a) { a.v = {}; }) == Issue::COUNT);
  CHECK(with([](Attributes &a) { a.s = {"-r-r"}; }) == Issue::COUNT);
  CHECK(with([](Attributes &a) { a.s = {"-r-rff"}; }) == Issue::COUNT);
  CHECK(with([](Attributes &a) { a.s = {}; }) == Issue::COUNT);
  CHECK(with([](Attributes &a) { a.s.assign(10, std::string(48, '-')); }) == Issue::COUNT);
  CHECK(with([](Attributes &a) { a.v.push_back(std::string(49, 'x')); }) == Issue::BAD_PIECE);
  CHECK(with([](Attributes &a) { a.v.assign(60, std::string(48, 'x')); }) == Issue::TOO_LONG);
  CHECK(with([](Attributes &a) { a.v.assign(MAX_PIECES + 1, "x"); }) == Issue::TOO_LONG);

  // An attribute that is no list, and a piece that is no text.
  std::unique_ptr<Doc> doc(new Doc());
  char scratch[V_BYTES];
  Input in;
  in.chosen = true;
  in.state = "x";
  in.has_fmt = true;
  in.fmt = 1;
  in.rev = "00000000";
  in.has_n = true;
  in.d_count = -1;
  CHECK(load(in, scratch, sizeof(scratch), *doc) == Issue::BAD_PIECE);
  const char *none[1] = {nullptr};
  in.d = none;
  in.d_count = 1;
  CHECK(load(in, scratch, sizeof(scratch), *doc) == Issue::BAD_PIECE);
  in.has_n = false;
  CHECK(load(in, scratch, sizeof(scratch), *doc) == Issue::COUNT);
}

static void test_grammar() {
  auto parse = [](const std::string &d) {
    std::unique_ptr<Doc> doc(new Doc());
    return parse_description(d.c_str(), *doc);
  };
  const std::string head = "1" + nn(800) + nn(480);
  CHECK(parse(head) == Issue::NONE);
  for (const std::string &d : {std::string(), std::string("1"), std::string("1m8d"), "3" + nn(800) + nn(480), "1" + nn(199) + nn(480),
                               "1" + nn(800) + nn(1281), std::string("1M8dc"), std::string("1zzzz")})
    CHECK(parse(d) == Issue::BAD_HEADER);
  CHECK(parse(head + "X0101") == Issue::BAD_RECORD);
  CHECK(parse(head + "m0101") == Issue::BAD_RECORD);
  CHECK(parse(head + " ") == Issue::BAD_RECORD);
  CHECK(parse(head + "\xC3\xA1") == Issue::BAD_RECORD);
  for (const char *r : {"V", "V0", "V01010", "V010101", "V0101013l", "V0101010x", "V0101010", "M010", "MA101", "M-101", "M01 1", "P0101",
                        "F0101", "F0101x", "F0101N", "A01", "T01010101", "T010101014", "T0101010"})
    CHECK(parse(head + r) == Issue::BAD_FIELD);
  CHECK(parse(head + "M" + nn(1280) + nn(1280)) == Issue::NONE);
  CHECK(parse(head + "M" + nn(1281) + nn(0)) == Issue::BAD_COORD);
  CHECK(parse(head + "T" + nn(0) + nn(0) + nn(48) + nn(1295) + "0") == Issue::BAD_COORD);
  CHECK(parse(head + "T010101010M0101") == Issue::BAD_ORDER);
  {
    Doc sel;
    CHECK(parse_description((head + "T010101012").c_str(), sel) == Issue::NONE);
    CHECK(sel.tap_count == 1 && sel.taps[0].is_select && !sel.taps[0].confirm);
  }
  std::string many = head, taps = head;
  for (int i = 0; i < MAX_SLOTS; ++i) many += "M0101";
  for (int i = 0; i < MAX_TAPS; ++i) taps += "T010101010";
  CHECK(parse(many) == Issue::NONE && parse(many + "M0101") == Issue::TOO_MANY);
  CHECK(parse(taps) == Issue::NONE && parse(taps + "T010101010") == Issue::TOO_MANY);
  CHECK(base36("zz") == 1295 && base36("00") == 0 && base36("0") == -1 && base36("") == -1 && base36("0Z") == -1);
}

static void test_capacity() {
  // The most the contract allows, every value as long as it may be: more than its 2400 bytes let through, and it fits.
  std::string d = "2" + nn(1280) + nn(800), v, s;
  for (int i = 0; i < MAX_SLOTS; ++i) {
    d += "V" + nn(i) + nn(i) + nn(90) + "2r1";
    v += (i ? "|" : "") + std::string("123456789...").substr(0, 12);
    s += "r";
  }
  for (int i = 0; i < MAX_TAPS; ++i) d += "T" + nn(i) + nn(i) + nn(48) + nn(48) + "1";
  CHECK(d.size() + 1 == D_BYTES);
  const auto doc = make(d, MAX_SLOTS, v, s).load_doc();
  CHECK(doc->issue == Issue::NONE && doc->slot_count == MAX_SLOTS && doc->tap_count == MAX_TAPS);
  CHECK(!std::strcmp(doc->slots[MAX_SLOTS - 1].text, "123456789...") && doc->slots[MAX_SLOTS - 1].state == 'r');
  CHECK(make(d + "T010101010", MAX_SLOTS, v, s).issue() == Issue::TOO_LONG);
  CHECK(make("1" + nn(200) + nn(200), 0, "", "").issue() == Issue::NONE);
  CHECK(make("1" + nn(200) + nn(200), 0, "x", "").issue() == Issue::COUNT);
  CHECK(make("1" + nn(200) + nn(200) + "V0101010l", 1, "", "-").issue() == Issue::NONE);
}

static std::string copied(const std::string &from, size_t size = TEXT_BYTES) {
  std::unique_ptr<char[]> out(new char[size]);
  copy_text(out.get(), size, from.data(), from.data() + from.size());
  return out.get();
}

static void test_text() {
  CHECK(copied("48,6 °C") == "48,6 °C");
  CHECK(copied("lassú fe…") == "lassú fe…");
  CHECK(copied("123456789012345") == "123456789012345");      // 15 bytes: just fits
  CHECK(copied("1234567890123456") == "123456789012…");       // one more: whole characters and the dots
  CHECK(copied("🔥🔥🔥🔥") == "🔥🔥🔥…");
  CHECK(copied("áááááááá") == "áááááá…");
  CHECK(copied("a\tb\x01" "c\x7F") == "a b c ");
  CHECK(copied("A\r\nB\x1F\x7F") == "A  B  ");
  CHECK(copied(" ~") == " ~");
  // Truncated multi-byte sequences (2, 3, and 4 bytes) never read past the end.
  CHECK(copied("\xC3") == "?" && copied("a\xC3") == "a?" && copied("\xC3" "a") == "?a");
  CHECK(copied("\xE2") == "?" && copied("\xE2\x80") == "??" && copied("\xE2\x82" "a") == "??a");
  CHECK(copied("\xF0") == "?" && copied("\xF0\x9F") == "??" && copied("\xF0\x9F\x94") == "???" &&
        copied("\xF0\x9F\x94" "a") == "???a");
  // Invalid lead bytes (0xF5..0xFF) and lone continuation bytes (0x80..0xBF).
  CHECK(copied("\x80") == "?" && copied("\xBF") == "?" && copied("\xB0" "C") == "?C");
  CHECK(copied("\xF5\x80\x80\x80") == "????" && copied("\xF6\xF7\xFE\xFF") == "????");
  // Overlong UTF-8 forms (C0/C1, E0 80..9F, F0 80..8F), surrogates (ED A0..BF), and > U+10FFFF (F4 90+).
  CHECK(copied("\xC0\x80") == "??" && copied("\xC0\xAF") == "??" && copied("\xC1\xBF") == "??");
  CHECK(copied("\xE0\x80\xAF") == "???" && copied("\xE0\x9F\xBF") == "???");
  CHECK(copied("\xF0\x80\x80\xAF") == "????" && copied("\xF0\x8F\xBF\xBF") == "????");
  CHECK(copied("\xED\xA0\x80") == "???" && copied("\xED\xBF\xBF") == "???");
  CHECK(copied("\xF4\x90\x80\x80") == "????");
  // Valid boundary codepoints around rejected ranges stay intact.
  CHECK(copied("\xC2\x80") == "\xC2\x80" && copied("\xE0\xA0\x80") == "\xE0\xA0\x80");
  CHECK(copied("\xED\x9F\xBF") == "\xED\x9F\xBF" && copied("\xEE\x80\x80") == "\xEE\x80\x80");
  CHECK(copied("\xF0\x90\x80\x80") == "\xF0\x90\x80\x80" && copied("\xF4\x8F\xBF\xBF") == "\xF4\x8F\xBF\xBF");
  // Small buffers (including smaller than the 3-byte ellipsis) never write out of bounds.
  CHECK(copied("abcdef", 4) == "\xE2\x80\xA6");
  CHECK(copied("a\xC2\xB0", 4) == "a\xC2\xB0" && copied("a\xC2\xB0" "C", 4) == "\xE2\x80\xA6");
  CHECK(copied("\xC2\xB0", 3) == "\xC2\xB0" && copied("\xC2\xB0" "C", 3).empty());
  CHECK(copied("a", 2) == "a" && copied("ab", 2).empty());
  CHECK(copied("abc", 1).empty());
  // utf8_len reads no byte past its limit: here the buffer ends with the first byte of a character.
  {
    std::unique_ptr<char[]> one(new char[1]);
    one[0] = '\xC3';
    CHECK(utf8_len(one.get(), 1) == 0);
    std::unique_ptr<char[]> euro(new char[3]);
    std::memcpy(euro.get(), "\xE2\x82\xAC", 3);
    CHECK(utf8_len(euro.get(), 2) == 0 && utf8_len(euro.get(), 3) == 3);
    CHECK(utf8_len("a", 1) == 1 && utf8_len("\xF0\x9F\x94\xA5") == 4 && utf8_len("\xF0\x9F\x94\xA5", 3) == 0);
    CHECK(copied(std::string("\xE2\x82\xAC", 2)) == "??");
  }
  // A character cut by the "|" of the next text is broken, never joined with it.
  Slot slots[2];
  CHECK(split_texts("\xC2|\xB0", 2, slots) && !std::strcmp(slots[0].text, "?") && !std::strcmp(slots[1].text, "?"));
  CHECK(whole("35", 100) == 35 && whole("0", 100) == 0 && whole("250", 100) == 100);
  for (const char *t : {"", "-1", "3,5", " 3", "12345678901234", "x"}) CHECK(whole(t, 100) == -1);
}

// Any bytes at all: nothing may be read or written beside its place (run it with -fsanitize=address,undefined), and
// whatever is accepted keeps its promises.
static void test_noise() {
  std::mt19937 random(20261220);
  auto pick = [&random](int most) { return static_cast<int>(random() % static_cast<unsigned>(most + 1)); };
  const Attributes good = sample();
  int accepted = 0;
  for (int round = 0; round < 60000; ++round) {
    Attributes a = good;
    if (round % 3 == 0) {
      a.n = pick(130) - 2;
      for (auto *list : {&a.d, &a.v, &a.s}) {
        list->assign(static_cast<size_t>(pick(5)), "");
        for (auto &piece : *list)
          for (int k = pick(52); k > 0; --k) piece += static_cast<char>(1 + pick(254));
      }
    } else {
      for (int k = 1 + pick(2); k > 0; --k) {
        auto &list = round % 2 ? a.d : pick(1) ? a.v : a.s;
        std::string &piece = list[static_cast<size_t>(pick(static_cast<int>(list.size()) - 1))];
        const size_t at = static_cast<size_t>(pick(static_cast<int>(piece.size())));
        switch (pick(2)) {
          case 0: piece.insert(at, 1, "0123zVMPFATlcr|-\xC3\xB0"[pick(17)]); break;
          case 1: if (at < piece.size()) piece.erase(at, 1); break;
          default: if (at < piece.size()) piece[at] = static_cast<char>(1 + pick(254)); break;
        }
      }
    }
    const auto doc = a.load_doc();
    if (doc->issue != Issue::NONE) continue;
    ++accepted;
    const int w = 60 + pick(1400), h = 60 + pick(900);
    const Mapping m = contain({0, 0, w, h}, doc->width, doc->height);
    const Metrics k;
    bool ok = doc->slot_count == a.n && doc->slot_count <= MAX_SLOTS && doc->tap_count <= MAX_TAPS;
    for (int i = 0; i < doc->slot_count; ++i) {
      const Slot &s = doc->slots[i];
      ok = ok && std::memchr(s.text, 0, TEXT_BYTES);
      for (const char *p = s.text; *p && ok;) {
        const int len = utf8_len(p);
        ok = len > 0;
        p += len;
      }
      const TextFit f = fit_text(s, map_len(m, s.w), k, [](const char *t, int font) { return int(std::strlen(t)) * (7 + 2 * font); });
      const Rect r = slot_rect(m, s, f, k, w, h);
      ok = ok && r.w >= 0 && r.w < 4000 && r.h >= 0 && r.h < 100 && r.x > -100 && r.y > -100 && r.x < w + 100 && r.y < h + 100;
      ok = ok && (s.kind != 'P' || bar_fill(s, r.w) <= r.w) && (s.state == '-' || mark_for(s.state));
    }
    const int hit = hit_tap(*doc, m, pick(w), pick(h), 40);
    CHECK(ok && hit < doc->tap_count);
  }
  std::printf("test_display: %d of 60000 damaged inputs were still valid\n", accepted);
  CHECK(accepted > 100);
}

static void test_mapping() {
  constexpr Mapping same_size = contain({0, 0, 1228, 685}, 1228, 685);
  static_assert(same_size.at.x == 0 && same_size.at.y == 0 && same_size.at.w == 1228 && same_size.at.h == 685, "1:1");
  bool exact = true;
  for (int v = 0; v <= 1228; ++v) exact = exact && map_px(same_size, v) == v;
  for (int v = 0; v <= 685; ++v) exact = exact && map_py(same_size, v) == v;
  CHECK(exact);
  const Mapping wide = contain({0, 0, 1000, 400}, 800, 400), tall = contain({10, 20, 400, 1000}, 800, 400);
  CHECK(wide.at.x == 100 && wide.at.y == 0 && wide.at.w == 800 && wide.at.h == 400);
  CHECK(tall.at.x == 10 && tall.at.w == 400 && tall.at.h == 200 && tall.at.y == 420);
  CHECK(map_px(tall, 800) == 410 && map_py(tall, 400) == 620 && map_len(tall, 100) == 50);
  CHECK(contain({0, 0, 0, 10}, 800, 400).at.empty() && contain({0, 0, 10, 10}, 0, 400).at.empty());
  CHECK(same(wide, wide) && !same(wide, tall));
}

static Slot slot(char kind, int x, int y, int w, char opt, char state, const char *text, int size = 0) {
  Slot s;
  s.kind = kind;
  s.x = static_cast<int16_t>(x);
  s.y = static_cast<int16_t>(y);
  s.w = static_cast<int16_t>(w);
  s.opt = opt;
  s.state = state;
  s.size = static_cast<uint8_t>(size);
  std::snprintf(s.text, sizeof(s.text), "%s", text);
  return s;
}

static void test_layout() {
  const Mapping m = contain({0, 0, 800, 400}, 800, 400);
  const Metrics k;  // a small letter is 8 wide here, each size 2 more
  auto measure = [](const char *t, int font) { return static_cast<int>(std::strlen(t)) * (8 + 2 * font); };
  auto rect_of = [&](const Slot &s) { return slot_rect(m, s, fit_text(s, s.w, k, measure), k, 800, 400); };

  Rect r = rect_of(slot('V', 100, 50, 80, 'l', '-', "12345"));
  CHECK(r.x == 100 - k.pad && r.w == 40 + 2 * k.pad && r.y == 49 && r.h == k.line[0] + 2);
  r = rect_of(slot('V', 100, 50, 80, 'r', '-', "12345"));
  CHECK(r.x + r.w - k.pad == 180);
  r = rect_of(slot('V', 100, 50, 80, 'c', '-', "12345"));
  CHECK(r.x + r.w / 2 == 140);
  // A value with a state has its mark in front of the text.
  r = rect_of(slot('V', 100, 50, 80, 'l', 'f', "12345"));
  CHECK(r.w == 40 + 2 * k.pad + 2 * k.mini + k.pad);
  CHECK(rect_of(slot('V', 100, 50, 80, 'l', '-', "")).empty());
  // Only an alarm has a ground of its own. Whatever the state, the mark and the text stay within the area that is drawn
  // again when the value changes, so nothing of an older one is left.
  for (char state : std::string("-rxfwmuhcdi0oz"))
    for (char align : {'l', 'c', 'r'})
      for (const char *text : {"", "1", "12345", "123456789012"}) {
        const Slot s = slot('V', 300, 50, 80, align, state, text);
        CHECK(value_framed(s) == (state == 'f'));
        const Rect a = rect_of(s);
        if (a.empty()) continue;
        const int text_from = k.pad + lead(s, k), text_to = text_from + fit_text(s, s.w, k, measure).width + 2;
        CHECK(text_to <= a.w + (text[0] ? 0 : k.pad) && k.line[0] <= a.h);
        if (value_marked(s)) CHECK(k.pad + 2 * k.mini + 1 <= a.w && 2 * k.mini + 1 <= a.h);
      }
  CHECK(!value_framed(slot('M', 0, 0, 0, 0, 'f', "")));
  CHECK(!rect_of(slot('V', 100, 50, 80, 'l', 'u', "")).empty());
  // A text too wide steps down, then grows over its width rather than losing a digit; it stays in the tile.
  TextFit f = fit_text(slot('V', 0, 0, 45, 'l', '-', "12345", 2), 45, k, measure);
  CHECK(f.font == 0 && f.width == 40);
  f = fit_text(slot('V', 0, 0, 55, 'l', '-', "12345", 2), 55, k, measure);
  CHECK(f.font == 1 && f.width == 50);
  f = fit_text(slot('V', 0, 0, 10, 'l', '-', "12345", 2), 10, k, measure);
  CHECK(f.font == 0 && f.width == 40);
  for (char align : {'l', 'c', 'r'})
    for (int x : {0, 795})
      for (int y : {0, 399}) {
        r = rect_of(slot('V', x, y, 5, align, 'r', "123456789012"));
        CHECK(r.x >= 0 && r.y >= 0 && r.x + r.w <= 800 && r.y + r.h <= 400);
      }
  // What shows nothing takes no room; what lies beside the picture is not drawn.
  CHECK(rect_of(slot('M', 100, 100, 0, 0, '-', "")).empty());
  for (char state : std::string("xuh-")) CHECK(rect_of(slot('F', 100, 100, 0, 'e', state, "")).empty());
  r = rect_of(slot('F', 100, 100, 0, 'e', 'r', ""));
  CHECK(r.x + k.arrow == 100 && r.y + k.arrow == 100 && r.w == 2 * k.arrow + 1);
  CHECK(rect_of(slot('M', 801, 100, 0, 0, 'r', "")).empty() && rect_of(slot('M', 100, 401, 0, 0, 'r', "")).empty());
  CHECK(!rect_of(slot('M', 800, 400, 0, 0, 'r', "")).empty());
  // A bell is always there; it is wider with a count.
  CHECK(rect_of(slot('A', 100, 100, 0, 0, '-', "0")).w == 2 * k.mark + 1);
  CHECK(rect_of(slot('A', 100, 100, 0, 0, 'f', "3")).w > 2 * k.mark + 1);

  // A position bar keeps its width and stays on the picture, also where it starts on the right edge.
  r = rect_of(slot('P', 10, 20, 60, 0, '-', "35"));
  CHECK(r.x == 10 && r.y == 20 && r.w == 60 && r.h == k.bar);
  r = rect_of(slot('P', 790, 20, 60, 0, '-', "35"));
  CHECK(r.w == 2 * k.bar && r.x + r.w == 800);
  r = rect_of(slot('P', 800, 20, 60, 0, '-', "35"));
  CHECK(r.w == 2 * k.bar && r.x + r.w == 800 && r.x >= 0);
  r = rect_of(slot('P', 800, 20, 0, 0, '-', "35"));
  CHECK(r.w == 2 * k.bar && r.x + r.w == 800);
  CHECK(rect_of(slot('P', 801, 20, 60, 0, '-', "35")).empty());

  CHECK(bar_fill(slot('P', 0, 0, 50, 0, '-', "0"), 50) == 0 && bar_fill(slot('P', 0, 0, 50, 0, '-', "100"), 50) == 50);
  CHECK(bar_fill(slot('P', 0, 0, 50, 0, '-', "50"), 50) == 25);
  CHECK(bar_fill(slot('P', 0, 0, 50, 0, '-', "1"), 20) == 1 && bar_fill(slot('P', 0, 0, 50, 0, '-', "99"), 20) == 19);
  CHECK(bar_fill(slot('P', 0, 0, 50, 0, 'u', "50"), 50) == -1 && bar_fill(slot('P', 0, 0, 50, 0, '-', ""), 50) == -1);
}

// What changes without a new `rev` reaches the drawing that shows: values, trend marks and the alarm list.
static void test_live_changes() {
  // A value with a trend, a bell with three names and one with two.
  auto live = [](const char *v, const char *s, const char *t, const char *a) {
    Attributes out = make("2" + nn(800) + nn(400) + "V" + nn(100) + nn(50) + nn(90) + "1l1" + "A" + nn(600) + nn(100) + "A" +
                              nn(600) + nn(200),
                          3, v, s);
    out.fmt = 3;
    out.p = "00000001";
    out.t = chunks(t);
    out.an = chunks("Kazán|Szivattyú|Puffer;Szűrő|Fagy");
    if (a) out.a = chunks(a);
    return out.load_doc();
  };
  std::vector<int> touched, fitted;
  auto take = [&](Doc &doc, const Doc &next) {
    touched.clear();
    fitted.clear();
    return take_values(doc, next, MOST_AREAS, -1, [&](int i) { touched.push_back(i); }, [&](int i) { fitted.push_back(i); });
  };
  auto names = [](const Doc &doc, int bell) {
    char out[ALARM_LINES_BYTES];
    const int n = active_alarm_list(doc, bell, out, sizeof(out));
    return std::to_string(n) + ":" + out;
  };

  // Issue #32: starts without an alarm, then one comes.
  auto doc = live("48,6|0|0", "---", "=..", "|");
  CHECK(doc->issue == Issue::NONE && names(*doc, 0) == "0:" && names(*doc, 1) == "0:");
  Change c = take(*doc, *live("48,6|1|0", "-f-", "=..", "1|"));
  CHECK(c.slots == 1 && c.answered && names(*doc, 0) == "1:Szivattyú" && names(*doc, 1) == "0:");
  // The same without the attribute at the start.
  doc = live("48,6|0|0", "---", "=..", nullptr);
  take(*doc, *live("48,6|0|1", "--f", "=..", "|1"));
  CHECK(names(*doc, 0) == "0:" && names(*doc, 1) == "1:Fagy");
  // Starts with alarm 0, then 1 and 2 are active.
  doc = live("48,6|1|0", "-f-", "=..", "0|");
  CHECK(names(*doc, 0) == "1:Kazán");
  take(*doc, *live("48,6|2|0", "-f-", "=..", "12|"));
  CHECK(names(*doc, 0) == "2:Szivattyú\nPuffer");
  // Another alarm with the same count: no element looks different, the list is a new one all the same.
  c = take(*doc, *live("48,6|2|0", "-f-", "=..", "02|"));
  CHECK(c.slots == 0 && touched.empty() && names(*doc, 0) == "2:Kazán\nPuffer");
  // All over, and the names left out of the message: nothing old stays.
  take(*doc, *live("48,6|0|0", "---", "=..", "|"));
  CHECK(names(*doc, 0) == "0:");
  doc = live("48,6|1|0", "-f-", "=..", "0|");
  auto bare = live("48,6|1|0", "-f-", "=..", "1|");
  bare->alarm_lists[0] = '\0';
  take(*doc, *bare);
  CHECK(names(*doc, 0) == "0:");
  // The names can come later too.
  take(*doc, *live("48,6|1|0", "-f-", "=..", "1|"));
  CHECK(names(*doc, 0) == "1:Szivattyú");

  // Issue #35: only the trend changes. The value is measured and drawn again, before and after, and is no answer to a tap.
  for (const char *from : {"+..", "-..", "=..", "..."})
    for (const char *to : {"+..", "-..", "=..", "..."}) {
      doc = live("48,6|0|0", "---", from, "|");
      c = take(*doc, *live("48,6|0|0", "---", to, "|"));
      CHECK(doc->slots[0].trend == to[0] && !c.answered && !c.all);
      const bool arrow_from = from[0] == '+' || from[0] == '-', arrow_to = to[0] == '+' || to[0] == '-';
      // "=" and "." both show no arrow.
      const bool other = from[0] != to[0] && (arrow_from || arrow_to);
      if (other) CHECK(c.slots == 1 && touched == std::vector<int>({0, 0}) && fitted == std::vector<int>({0}));
      if (from[0] == to[0]) CHECK(c.slots == 0 && touched.empty());
    }

  // The arrow lies within what is drawn again, wherever the value stands, and moves no text that has room.
  const Mapping m = contain({0, 0, 800, 400}, 800, 400);
  const Metrics k;
  for (char align : {'l', 'c', 'r'})
    for (char state : {'-', 'r'})
      for (int x : {0, 300, 795}) {
        const Slot s = slot('V', x, 50, 80, align, state, "12345");
        TextFit f;
        f.width = 40;
        const Rect plain = slot_rect(m, s, f, k, 800, 400);
        f.arrow = 12;
        const Rect r = slot_rect(m, s, f, k, 800, 400);
        CHECK(k.pad + lead(s, k) + f.width + f.arrow <= r.w && r.w == plain.w + f.arrow && r.h == plain.h);
        CHECK(r.x >= 0 && r.x + r.w <= 800);
        if (x == 300) CHECK(r.x == plain.x);
      }
}

static void test_taps() {
  const auto doc = sample().load_doc();  // areas: 280,180 48x48 (asks first) and 320,180 60x60
  const Mapping m = contain({0, 0, 1228, 685}, 1228, 685);
  CHECK(hit_tap(*doc, m, 290, 190, 40) == 0 && hit_tap(*doc, m, 370, 230, 40) == 1);
  CHECK(hit_tap(*doc, m, 280, 180, 40) == 0 && hit_tap(*doc, m, 279, 190, 40) == -1 && hit_tap(*doc, m, 380, 190, 40) == -1);
  CHECK(hit_tap(*doc, m, 322, 204, 40) == 0 && hit_tap(*doc, m, 327, 215, 40) == 1);  // in both: the nearer middle
  CHECK(hit_tap(*doc, m, -1, -1, 40) == -1);
  // At a quarter of the size an area is 12 px: a finger still finds it.
  const Mapping small = contain({0, 0, 307, 171}, 1228, 685);
  CHECK(hit_tap(*doc, small, 76 - 12, 51, 40) == 0 && hit_tap(*doc, small, 76 - 30, 51, 40) == -1);
  // An area smaller than the contract's 48x48 (the integration refuses those) is no error here: on the glass it is a
  // finger wide and high around its middle anyway.
  Doc tiny = *doc;
  tiny.taps[1] = Tap{600, 500, 1, 1, false};
  const Rect t = tap_rect(m, tiny.taps[1], 40);
  CHECK(t.w == 40 && t.h == 40 && t.x == 600 - 19 && t.y == 500 - 19);
  CHECK(hit_tap(tiny, m, 615, 515, 40) == 1 && hit_tap(tiny, m, 621, 500, 40) == -1);
  Doc bad = *doc;
  bad.issue = Issue::COUNT;
  CHECK(hit_tap(bad, m, 290, 190, 40) == -1);
  Doc away = *doc;
  away.taps[0].x = 1230;
  CHECK(hit_tap(away, m, 1235, 190, 40) == -1);

  CHECK(same_layout(*doc, *doc) && !same_layout(*doc, away));
  Doc moved = *doc;
  moved.slots[4].y = 1;
  CHECK(!same_layout(*doc, moved));

  // A tap sent from a popup is framed on its own drawing only.
  CHECK(same_drawing(*doc, "image.a", "image.a", "0123abcd") && !same_drawing(*doc, "image.a", "image.b", "0123abcd"));
  CHECK(!same_drawing(*doc, "image.a", "image.a", "0123abce") && !same_drawing(bad, "image.a", "image.a", "0123abcd"));

  // What may be the answer to a tap.
  CHECK(answers_tap(slot('M', 0, 0, 0, 0, 'x', ""), slot('M', 0, 0, 0, 0, 'r', "")));
  CHECK(!answers_tap(slot('V', 0, 0, 9, 'l', '-', "21,5"), slot('V', 0, 0, 9, 'l', '-', "21,6")));
  CHECK(!answers_tap(slot('V', 0, 0, 9, 'l', '-', "1"), slot('V', 0, 0, 9, 'l', '-', "-1")));
  CHECK(answers_tap(slot('V', 0, 0, 9, 'l', '-', "Ki"), slot('V', 0, 0, 9, 'l', '-', "Be")));
  CHECK(!answers_tap(slot('P', 0, 0, 9, 0, '-', "1"), slot('P', 0, 0, 9, 0, '-', "2")));
  // Issue #37: a number answers only where the value that was set may show, a switch never by a number.
  for (char kind : {'V', 'P'}) {
    CHECK(answers_tap(slot(kind, 0, 0, 9, 'l', '-', "40"), slot(kind, 0, 0, 9, 'l', '-', "60"), true));
    CHECK(!answers_tap(slot(kind, 0, 0, 9, 'l', '-', "40"), slot(kind, 0, 0, 9, 'l', '-', "40"), true));
  }

  // Issue #37: a popup's drawing is gone with another `rev`, and when the entity has no drawing.
  CHECK(!drawing_gone("", "2026-12-31T10:00:00", "0123abcd", "0123abcd") && !drawing_gone(nullptr, "unknown", "0123abcd", "0123abcd"));
  CHECK(drawing_gone("", "2026-12-31T10:00:00", "0123abce", "0123abcd") && drawing_gone("", "x", "", "0123abcd"));
  CHECK(drawing_gone("", "unavailable", "0123abcd", "0123abcd") && drawing_gone("", "x", nullptr, "0123abcd"));
  CHECK(drawing_gone("loading", "x", "0123abcd", "0123abcd") && drawing_gone("", "", "0123abcd", "0123abcd"));
}

static void test_marks() {
  // Every state of the contract has a mark, and no two have the same sign: never by colour alone.
  const std::string states = "rxfwmuhcdi0oz";
  CHECK(MARK_COUNT == static_cast<int>(states.size()));
  std::set<std::string> signs;
  for (char state : states) {
    const Mark *m = mark_for(state);
    CHECK(m && m->state == state && (m->count > 0 || m->text));
    if (!m) continue;
    std::string sign = m->text ? m->text : "";
    for (int i = 0; i < m->count; ++i) {
      const Prim &p = m->prims[i];
      sign += std::to_string(int(p.op));
      for (int v : {p.a, p.b, p.c, p.d, p.e, p.f}) sign += "," + std::to_string(v);
      // Within the badge (an arc's d and e are angles).
      for (int v : {p.a, p.b, p.c}) CHECK(v >= -14 && v <= 14);
      if (p.op != Op::ARC)
        for (int v : {p.d, p.e, p.f}) CHECK(v >= -14 && v <= 14);
    }
    CHECK(signs.insert(sign).second);
    CHECK(state_known(state));
  }
  CHECK(mark_for('-') == nullptr && state_known('-') && !state_known('q'));
  CHECK(mark_for('q') == mark_for('u') && mark_for('\xC3') == mark_for('u'));
  CHECK(mark_for('f')->badge != mark_for('w')->badge && mark_for('f')->badge != mark_for('h')->badge);
  CHECK(unit_px(16, 12) == 12 && unit_px(-16, 12) == -12 && unit_px(8, 12) == -unit_px(-8, 12));
}

// Issue #16: the badge that says the picture is not current, and never within the grace period.
static void test_lag() {
  Freshness f;
  f.drawn = f.place = true;
  CHECK(lag_of(f) == Lag::NONE);
  // A newer version is on its way: quiet within the grace period, the clock after it.
  f.behind = true;
  f.behind_ms = PICTURE_GRACE_MS - 1;
  CHECK(lag_of(f) == Lag::NONE);
  f.behind_ms = PICTURE_GRACE_MS;
  CHECK(lag_of(f) == Lag::OLD_PICTURE);
  // No picture came at all: that badge, also before anything fell behind.
  f.missing = true;
  CHECK(lag_of(f) == Lag::NO_PICTURE);
  f.behind = false;
  f.behind_ms = 0;
  CHECK(lag_of(f) == Lag::NO_PICTURE);
  // A message instead of the drawing, or a screen without pictures (its own line says so): no badge.
  Freshness g = f;
  g.drawn = false;
  CHECK(lag_of(g) == Lag::NONE);
  g = f;
  g.place = false;
  CHECK(lag_of(g) == Lag::NONE);
  g.behind = true;
  g.behind_ms = 10 * PICTURE_GRACE_MS;
  CHECK(lag_of(g) == Lag::NONE);

  // Two badges of their own shape, hollow (quiet), each sign within the badge and unlike every state mark.
  const Mark *old = lag_mark(Lag::OLD_PICTURE), *none = lag_mark(Lag::NO_PICTURE);
  CHECK(lag_mark(Lag::NONE) == nullptr && old && none && old != none);
  CHECK(old->badge != none->badge && old->hue == Hue::HOLLOW && none->hue == Hue::HOLLOW);
  for (const Mark *m : {old, none}) {
    CHECK(m->count > 0 && !m->text);
    for (int i = 0; i < m->count; ++i)
      for (int v : {m->prims[i].a, m->prims[i].b, m->prims[i].c, m->prims[i].d, m->prims[i].e, m->prims[i].f})
        CHECK(v >= -14 && v <= 14);
    for (const Mark &state : MARKS) CHECK(state.prims != m->prims);
  }

  // In the top right corner, wholly within the tile, for the smallest tile too.
  for (int w : {MIN_SIDE, 480, MAX_SIDE}) {
    const Rect r = lag_rect(w, 10, 4);
    CHECK(r.x + r.w == w - 4 && r.y == 4 && r.w == 21 && r.h == 21 && r.x > w / 2);
  }
}

// The room of a popup on every board of the pinned Tessera (its boards.json, both ways up), in pixels: its width (WIDE and
// ALERT) and most height, the close key in its top right corner with its gap, the line heights of the title and the body,
// 7 mm of glass, ui::px(8) and the size of the body's letters.
struct PopupRoom {
  int wide, alert, height, key, corner, title, body, mm7, gap, letter;
};
static const PopupRoom ROOMS[] = {
    {178, 178, 258, 40, 46, 13, 13, 40, 8, 11},  // 240x320 cyd, cyd9342
    {258, 258, 178, 40, 46, 13, 13, 40, 8, 11},  // 320x240 cyd, cyd9342
    {234, 234, 394, 58, 68, 20, 19, 46, 8, 16},  // 320x480 jc3248w535, waveshare35, wt32sc01plus
    {242, 242, 368, 51, 60, 18, 16, 40, 7, 14},  // 320x480 freenovefnk0104s
    {258, 258, 272, 41, 47, 13, 13, 41, 8, 11},  // 320x480 hosyond40
    {394, 363, 234, 58, 68, 20, 19, 46, 8, 16},  // 480x320 jc3248w535, waveshare35, wt32sc01plus
    {402, 317, 242, 51, 60, 18, 16, 40, 7, 14},  // 480x320 freenovefnk0104s
    {418, 264, 258, 41, 47, 13, 13, 41, 8, 11},  // 480x320 hosyond40
    {390, 374, 390, 60, 70, 21, 19, 48, 8, 16},  // 480x480 guition, waveshare4b, waveshare4v4
    {390, 378, 390, 61, 71, 21, 19, 48, 8, 16},  // 480x480 sensecapd1
    {358, 358, 600, 83, 97, 29, 26, 66, 11, 22},  // 480x800 reterminalsticky
    {366, 366, 556, 77, 90, 27, 23, 61, 10, 20},  // 480x800 jc4880p443, waveshare43, waveshare43c
    {382, 382, 478, 66, 77, 23, 21, 52, 9, 18},  // 480x800 jc8048w550ci, waveshare5
    {410, 292, 444, 47, 55, 16, 15, 37, 6, 13},  // 480x800 sunton8048s070, waveshare7
    {414, 273, 446, 44, 51, 15, 14, 35, 6, 12},  // 480x800 reterminale1001
    {678, 518, 358, 83, 97, 29, 26, 66, 11, 22},  // 800x480 reterminalsticky
    {686, 480, 366, 77, 90, 27, 23, 61, 10, 20},  // 800x480 jc4880p443, waveshare43, waveshare43c
    {702, 412, 382, 66, 77, 23, 21, 52, 9, 18},  // 800x480 jc8048w550ci, waveshare5
    {730, 292, 338, 47, 55, 16, 15, 37, 6, 13},  // 800x480 sunton8048s070, waveshare7
    {734, 286, 316, 44, 51, 15, 14, 35, 6, 12},  // 800x480 reterminale1001
    {586, 562, 586, 90, 105, 32, 28, 71, 12, 24},  // 720x720 wavesharep4
    {934, 374, 434, 60, 70, 21, 19, 48, 8, 16},  // 1024x600 jc1060p470, jc1060p470v2, waveshare7b, ...
    {962, 377, 328, 52, 59, 14, 13, 33, 6, 11},  // 1024x600 crowpanel101
    {510, 374, 568, 60, 70, 21, 19, 48, 8, 16},  // 600x1024 jc1060p470, jc1060p470v2, waveshare7b, ...
    {538, 258, 582, 52, 59, 14, 13, 33, 6, 11},  // 600x1024 crowpanel101
    {1126, 649, 566, 104, 121, 36, 33, 82, 14, 28},  // 1280x720 tab5
    {1170, 465, 539, 74, 86, 26, 23, 59, 10, 20},  // 1280x720 wavesharep47
    {566, 566, 752, 104, 121, 36, 33, 82, 14, 28},  // 720x1280 tab5
    {610, 465, 712, 74, 86, 26, 23, 59, 10, 20},  // 720x1280 wavesharep47
    {1182, 462, 483, 83, 94, 23, 21, 53, 9, 18},  // 1280x800 reterminald1001
    {1202, 472, 440, 66, 75, 19, 16, 42, 7, 14},  // 1280x800 jc8012p4a1, jc8012p4a1v2, jc8012p4a1v3, ...
    {702, 416, 718, 83, 94, 23, 21, 53, 9, 18},  // 800x1280 reterminald1001
    {722, 330, 728, 66, 75, 19, 16, 42, 7, 14},  // 800x1280 jc8012p4a1, jc8012p4a1v2, jc8012p4a1v3, ...
};

static void test_popups() {
  auto meet = [](const Rect &a, const Rect &b) {
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
  };
  for (const PopupRoom &m : ROOMS) {
    const Rect close{m.wide - m.key, 0, m.key, m.key};
    const int head = head_height(m.title, m.key);
    // Issue #33: no key of an option picker or of the trend's three lies under the close key, and all are in the room.
    for (int count = 1; count <= 12; ++count) {
      const OptionGrid g = option_grid(count, m.wide, m.height, head + m.gap * 5 / 4, m.gap, m.gap / 2, m.mm7 * 9 / 7, m.mm7 * 4 / 7);
      for (int i = 0; i < count; ++i) {
        const Rect a = g.key(i);
        CHECK(!meet(a, close) && a.x >= 0 && a.x + a.w <= m.wide && a.y + a.h <= m.height && a.h >= m.body);
        for (int j = 0; j < i; ++j) CHECK(!meet(a, g.key(j)));
      }
    }
    CHECK(!meet({0, head + m.gap, m.wide, m.mm7 * 8 / 7}, close) && head >= m.title);

    // Issue #41: twelve names all show, whole and clear of the close key, on every board, also the longest the contract
    // has (24 bytes). In Roboto a letter of such names is 0.46 of the font's size wide. The three 3.5 inch boards on
    // their side have room for ten lines, so there the list takes two columns.
    const bool low = m.height == 234;
    auto check = [&](const char *name, int percent) {
      auto measure = [&](const char *s) { return (static_cast<int>(std::strlen(s)) * m.letter * percent + 99) / 100; };
      std::string names;
      for (int i = 0; i < 12; ++i) names += (i ? "\n" : "") + std::string(name);
      const ListLayout l = list_layout(names.c_str(), m.alert, m.height, m.key, m.corner, m.title, m.gap, m.body, measure);
      for (int c = 0; c < l.columns; ++c) {
        const Rect a{c * l.step, l.top, l.width, l.height[c]};
        CHECK(!meet(a, {m.alert - m.key, 0, m.key, m.key}) && a.x + a.w <= m.alert && a.y + a.h <= m.height);
        CHECK(a.y >= m.title && a.h % m.body == 0 && a.h > 0);
      }
      if (l.columns == 2) CHECK(l.step >= l.width + m.gap && l.split == static_cast<int>(std::strlen(name) + 1) * 6);
      else CHECK(l.split == static_cast<int>(names.size()));
      return l;
    };
    for (const char *name : {"Szivattyú 1", "Kazán hibajel", "Puffer felso homerseklet"}) {
      const ListLayout l = check(name, 46);
      CHECK(l.whole());
      // The longest wrap in the 3.5 inch boards' upright column; the others stand on a line each.
      if (std::strlen(name) < 20) CHECK(l.lines == 12 && l.columns == (low ? 2 : 1));
    }
    // Much wider letters (all capitals) wrap; where they do not fit the label ends with dots, still within the room.
    const ListLayout wide = check("PUFFER FELSO HOMERSEKLET", 65);
    if (low) CHECK(!wide.whole() && wide.columns == 1 && wide.shown == 10);
  }
  // A title higher than the close key keeps its height.
  CHECK(head_height(50, 40) == 50);
  // A list is as high as its lines, and in a low room it ends with a whole line.
  CHECK(list_height(3, 13, 157) == 39 && list_height(12, 13, 157) == 156 && list_height(12, 13, 155) == 143);
  CHECK(list_height(0, 13, 157) == 13 && list_height(5, 13, 3) == 13 && list_height(5, 0, 100) == 0);
  // A long name wraps between its words and takes more lines, a long word is broken; an empty list has none.
  auto measure = [](const char *s) { return static_cast<int>(std::strlen(s)) * 10; };
  auto lines = [&](const char *s, int width) { return list_lines(s, s + std::strlen(s), width, measure); };
  CHECK(lines("", 100) == 0 && lines("Fagy", 100) == 1 && lines("Fagy\nPuffer 1", 100) == 2);
  CHECK(lines("Fagy\nPuffer felso homerseklet", 150) == 3 && lines("Puffer felso homerseklet", 240) == 1);
  CHECK(lines("Puffer felso homerseklet", 120) == 2 && lines("Puffer felso homerseklet", 119) == 3);
  CHECK(lines("Fagy Fagy Fagy Fagy", 90) == 2 && lines("abcdefghijklmnopqrst", 100) == 2 && lines("Fagy", 0) == 1);
  CHECK(lines("a abcdefghijklmnopqrst b", 100) >= 3);
  // An odd list has the longer half in front, and one name never makes two columns.
  ListLayout l = list_layout("a\nb\nc\nd\ne", 100, 50, 20, 25, 10, 5, 10, measure);
  CHECK(l.columns == 2 && l.split == 6 && l.top == 25 && l.height[0] == 20 && l.height[1] == 20 && !l.whole());
  l = list_layout("Puffer felso homerseklet", 60, 30, 20, 25, 10, 5, 10, measure);
  CHECK(l.columns == 1 && l.split == 24 && !l.whole() && l.height[0] == 10);
  l = list_layout("", 100, 50, 20, 25, 10, 5, 10, measure);
  CHECK(l.columns == 1 && l.split == 0 && l.whole() && l.height[0] == 10);
}

// Issues #33, #41 and #42 in the code of the popups, which needs LVGL and so is only read here.
static void test_popup_code() {
  auto body_of = [](const std::string &code, const std::string &name) {
    const size_t from = code.find("class " + name + " :"), to = code.find("\n};", from);
    CHECK(from != std::string::npos && to != std::string::npos);
    return from == std::string::npos ? std::string() : code.substr(from, to - from);
  };
  const std::string display = read_file("components/hvac_drawer/hvac_display.cpp");
  const std::string schema = read_file("components/hvac_drawer/hvac_drawer.cpp");
  // The two places the keys start from, not only the title's.
  CHECK(body_of(display, "TrendPopup").find("const int by = head_height(title_h, c.key) + gap;") != std::string::npos);
  CHECK(body_of(display, "SelectPopup").find("top_y_ = head_height(title_h, c.key) + ui::px(10);") != std::string::npos);
  const std::string list = body_of(display, "AlarmListPopup");
  CHECK(list.find("list_layout(") != std::string::npos && list.find("ui::mm(") == std::string::npos);
  // Tessera takes ui::takes_taps, which PopupKey::make calls, in a popup's open() only.
  int made = 0;
  for (const auto &[code, name] : {std::pair<const std::string &, const char *>(display, "TapPopup"), {display, "TrendPopup"},
                                   {display, "SelectPopup"}, {display, "NumberPopup"}, {schema, "ConfirmPopup"}}) {
    const std::string body = body_of(code, name);
    const size_t open = body.find("  void open("), end = body.find("\n  }\n", open);
    CHECK(open != std::string::npos && end != std::string::npos);
    CHECK(body.find("make(") != std::string::npos);
    for (size_t at = body.find("make("); at != std::string::npos; at = body.find("make(", at + 1), ++made) {
      if (at < open || at > end) std::printf("a key is made outside open(): %s\n", name);
      CHECK(at > open && at < end);
    }
  }
  CHECK(made >= 9);

  auto has = [&](const char *name, const std::string &words) {
    const bool found = body_of(display, name).find(words) != std::string::npos;
    if (!found) std::printf("%s has no: %s\n", name, words.c_str());
    CHECK(found);
  };
  // Issue #37: every popup of a tap area closes with its drawing, frees its question and tells what it sent.
  for (const char *name : {"TapPopup", "SelectPopup", "NumberPopup"}) {
    has(name, "void on_state(JsonObjectConst data) override { close_when_gone(plugin_, data, rev_); }");
    has(name, "plugin_->end_question(");
    has(name, "plugin_->tell_tap(entity_, rev_, index_, ");
  }
  // What they close with, and the area that waits, reach the functions that decide.
  auto code_has = [&](const std::string &words) {
    if (display.find(words) == std::string::npos) std::printf("hvac_display.cpp has no: %s\n", words.c_str());
    CHECK(display.find(words) != std::string::npos);
  };
  code_has("void close_when_gone(HvacDrawerPlugin *plugin, JsonObjectConst data, const char *rev) {\n"
           "  if (drawing_gone(data[\"wait\"] | \"\", data[\"state\"] | \"\", data[\"attributes\"][\"rev\"] | \"\", rev)) "
           "tessera::close_popup(plugin);\n}");
  code_has("take_values(doc_, next, MOST_AREAS, pending_, ");
  code_has("const bool missed = misses_answer(doc_, pending_, pending_value_);");
  code_has("if (missed) note(");
  code_has("sent(last.index, last.sent, last.value);");
  code_has("  sent_tap_.value = value;\n");
  code_has("    pending_value_ = value;\n");
  has("NumberPopup", "send_number(entity_, rev_, index_, value_), value_);");
  // Issue #36: a tapped bell takes its text from bell_list, and has one with a count alone too.
  code_has("const BellList list = bell_list(doc_, i, lines, sizeof(lines));");
  code_has("if (!list.names && !list.count) continue;");
  code_has("tessera::fill(plugin_->text(\"alarm_list_count\"), \"count\", std::to_string(list.count))");
  // Issue #40: every number of an answer is cleaned, and every one shown takes the answer's decimal sign.
  for (const char *field : {"current", "min", "max"}) has("NumberPopup", "clean_number(res[\"" + std::string(field) + "\"].as<double>())");
  has("NumberPopup", "clean_number(res[\"step\"] | 1.0)");
  has("NumberPopup", "sign_ = decimal_sign(res[\"decimal\"] | \"\");");
  has("NumberPopup", "range_txt, sizeof(range_txt), sign_);");
  has("NumberPopup", "format_number(value_, step_, unit_, buf, sizeof(buf), sign_);");
  for (const char *field : {"min", "max"}) has("TrendPopup", "clean_number(res[\"" + std::string(field) + "\"] | 0.0)");
  has("TrendPopup", "format_extremes(min_, max_, unit, decimal_sign(res[\"decimal\"] | \"\"), info, sizeof(info));");
  // Issue #38: a request goes out in its turn only, and a refusal is not "no data" before the next try.
  has("TrendPopup", "void on_interval(uint32_t) override { ask_in_turn(); }");
  has("TrendPopup", "if (!pace_.due(now)) return;");
  has("TrendPopup", "if (!pace_.refused(msg[\"error\"] | \"\")) no_data();");
  has("TrendPopup", "pace_.sent(last.ms)");
  has("TrendPopup", "if (req_id_) plugin_->tell_history(entity_, slot_, now);");
  // Choosing a span or asking for it leaves the curve that shows; only no_data() and an answer take it away.
  const std::string trend = body_of(display, "TrendPopup");
  for (const char *name : {"  void request_history(int hours) {", "  void ask_in_turn() {"}) {
    const size_t from = trend.find(name), to = trend.find("\n  }\n", from);
    CHECK(from != std::string::npos && to != std::string::npos);
    const std::string body = trend.substr(from, to - from);
    CHECK(body.find("count_") == std::string::npos && body.find("points_") == std::string::npos);
    const size_t none = body.find("no_data()");
    CHECK(none == std::string::npos || body.find("if (req_id_) plugin_->tell_history(entity_, slot_, now);\n    else no_data();") != std::string::npos);
    CHECK(none == std::string::npos || body.find("no_data()", none + 1) == std::string::npos);
  }
  // Issue #39: the two step keys take fast taps, the other two do not.
  has("NumberPopup", "bool tap_repeats() override {");
  has("NumberPopup", "return minus_key_.hit(at.x, at.y) || plus_key_.hit(at.x, at.y);");
}

// Issue #43: what the documents and texts say of the code.
static void test_docs() {
  const std::string list = read_file("docs/KIJELZOS-PROBA.md"), manifest = read_file("tessera-plugin.yaml");
  // Every row of the checklist has a number of its own, and stands in the section of that number.
  std::istringstream lines(list);
  std::set<std::string> seen;
  std::string line, section;
  while (std::getline(lines, line)) {
    if (line.rfind("## ", 0) == 0) section = line.substr(3, line.find('.') == std::string::npos ? 0 : line.find('.') - 3);
    if (line.rfind("| ", 0) != 0 || line.size() < 3 || line[2] < '0' || line[2] > '9') continue;
    const std::string id = line.substr(2, line.find(' ', 2) - 2);
    const bool good = seen.insert(id).second && id.substr(0, id.find('.')) == section;
    if (!good) std::printf("docs/KIJELZOS-PROBA.md: row %s in section %s\n", id.c_str(), section.c_str());
    CHECK(good);
  }
  CHECK(seen.size() > 30);
  // The picture tile's memory is the one the manifest has.
  const size_t tile = manifest.find("id: picture"), at = manifest.find("memory: ", tile);
  CHECK(tile != std::string::npos && at != std::string::npos);
  const std::string memory = std::to_string(std::atoi(manifest.c_str() + at + 8));
  CHECK(memory.size() > 3 && list.find("A manifest becslése " + memory + " B") != std::string::npos);
  // An old scheme is exported again in the form the card makes now.
  for (const char *file : {"translations/en.json", "translations/hu.json"}) {
    const std::string text = read_file(file);
    const size_t from = text.find("\"legacy_v1\""), to = text.find('\n', from);
    CHECK(from != std::string::npos && text.substr(from, to - from).find("v3") != std::string::npos &&
          text.substr(from, to - from).find("v2") == std::string::npos);
  }
  CHECK(read_file("components/hvac_drawer/hvac_display.h").find("`hvac-display` 1 to 3)") != std::string::npos && FMT == 3);
}

// Issue #37: what shows the value that a tap area sets, on drawings the card itself laid out (tests/card_layouts.h).
static void test_set_values() {
  auto nothing = [](int) {};
  int valves = 0, valve_bars_off = 0, labels = 0, unknown = 0, unknown_missed = 0;
  for (const auto &layout : card_layouts::LAYOUTS) {
    auto drawing = std::make_unique<Doc>();
    Doc &doc = *drawing;
    CHECK(parse_description(layout.d, doc) == Issue::NONE && doc.tap_count > 0);
    for (int i = 0; i < doc.slot_count; ++i) std::strcpy(doc.slots[i].text, "40");
    std::istringstream areas(layout.own);
    std::string area;
    for (int tap = 0; tap < doc.tap_count; ++tap) {
      area.clear();
      std::getline(areas, area, ';');
      CHECK(doc.taps[tap].is_number);
      std::set<int> own;
      std::istringstream list(area);
      for (std::string one; std::getline(list, one, ',');) own.insert(std::stoi(one));
      if (own.empty()) {
        // The value shows nowhere, so nothing is missing.
        ++unknown;
        unknown_missed += misses_answer(doc, tap, 60);
        continue;
      }
      for (int i : own) {
        // Setting it from 40 to 60 is answered by the element that shows it, on this area only.
        auto now = std::make_unique<Doc>(doc), next = std::make_unique<Doc>(doc);
        std::strcpy(next->slots[i].text, "60");
        const bool answered = take_values(*now, *next, MOST_AREAS, tap, nothing, nothing).answered;
        if (!answered) std::printf("no answer: tap %d, element %d of %s\n", tap, i, layout.d);
        CHECK(answered);
        CHECK(!misses_answer(*now, tap, 60));
        *now = doc;
        CHECK(!take_values(*now, *next, MOST_AREAS, -1, nothing, nothing).answered);
        now->taps[tap].is_number = false;
        CHECK(!take_values(*now, *next, MOST_AREAS, tap, nothing, nothing).answered);
        const Slot &s = doc.slots[i];
        const Tap &t = doc.taps[tap];
        if (s.kind == 'V') {
          // Another value close by is no answer, and one that did not change is said.
          ++labels;
          CHECK(misses_answer(doc, tap, 60));
          for (int k = 0; k < doc.slot_count; ++k) CHECK(k == i || shows_tap(doc, tap, k) == Shows::NO);
        } else if (layout.kind == card_layouts::VALVE) {
          ++valves;
          valve_bars_off += s.y >= t.y + t.h;
          CHECK(misses_answer(doc, tap, 60) == (shows_tap(doc, tap, i) == Shows::SURE));
        }
      }
    }
  }
  std::printf("test_display: %d valve bars (%d under the area), %d labels, %d areas without a value (%d told as missed)\n",
              valves, valve_bars_off, labels, unknown, unknown_missed);
  CHECK(valves >= 70 && valve_bars_off >= 60 && labels > 200 && unknown > 20);
  CHECK(unknown_missed == 0);

  // A value rounded to the same words is no miss; a switch without an answer is one, and so is no area at all none.
  CHECK(reads("22 °C", 21.5) && reads("21,5 °C", 21.5) && reads("-3.50", -3.5) && reads("P1: 21", 21.4) && reads("40", 40));
  CHECK(!reads("21,5", 22) && !reads("22", 21.4) && !reads("3", -3) && !reads("", 0) && !reads("22", NAN) && !reads("--", 0));
  Doc doc;
  doc.width = doc.height = 480;
  doc.slot_count = doc.tap_count = 1;
  doc.slots[0] = slot('V', 104, 114, 40, 'l', '-', "22");
  doc.taps[0].x = 100, doc.taps[0].y = 98, doc.taps[0].w = doc.taps[0].h = 48;
  CHECK(misses_answer(doc, 0, 21.5) && !misses_answer(doc, -1, NAN) && !misses_answer(doc, 1, NAN));
  doc.taps[0].is_number = true;
  CHECK(!misses_answer(doc, 0, 21.5) && misses_answer(doc, 0, 23));
  doc.taps[0].is_number = false;
  doc.taps[0].is_select = true;
  CHECK(misses_answer(doc, 0, NAN));
  doc.slots[0].x = 200;
  CHECK(!misses_answer(doc, 0, NAN));
}

// Issue #38: an integration that answers a value's history once in 2 seconds, and a finger that changes the span.
static void test_history_pace() {
  struct Hub {
    uint32_t last = 0;
    bool any = false;
    int refused = 0;
    bool ask(uint32_t at) {
      if (any && at - last < 2000) return ++refused, false;
      any = true;
      last = at;
      return true;
    }
  };
  const uint32_t start = 0xFFFFF000u;  // millis() runs over in the middle
  // The popup opens with 24 hours; one or more other spans are chosen soon after. The last one is answered, none refused.
  for (uint32_t delay : {0u, 100u, 300u, 1000u, 1900u, 2100u, 2300u, 5000u})
    for (int spans : {1, 2, 5}) {
      Hub hub;
      HistoryPace pace;
      int wanted = 0, answered = -1;
      uint32_t answered_at = 0;
      pace.want();
      for (uint32_t t = 0; t <= 12000; t += 50) {
        if (wanted < spans && t >= delay + 150u * wanted) {
          ++wanted;
          pace.want();
        } else if (t % 250) {
          continue;
        }
        if (!pace.due(start + t)) continue;
        pace.sent(start + t);
        if (hub.ask(start + t)) answered = wanted, answered_at = t;
        else pace.refused("Home Assistant refused the command.");
      }
      CHECK(hub.refused == 0 && answered == spans && !pace.wanted);
      CHECK(answered_at <= delay + 150u * spans + 2 * HistoryPace::GAP_MS + 500);
    }
  // Another screen asked first: refused once, in its turn it is answered.
  Hub hub;
  hub.ask(start - 500);
  HistoryPace pace;
  pace.want();
  CHECK(pace.due(start));
  pace.sent(start);
  CHECK(!hub.ask(start) && pace.refused("Home Assistant refused the command.") && !pace.due(start + 2000));
  CHECK(pace.due(start + HistoryPace::GAP_MS) && hub.ask(start + HistoryPace::GAP_MS));
  // No history at all: one more try, then it is said. A refusal that says why is tried longer, but not for ever.
  pace.want();
  CHECK(pace.refused("Home Assistant refused the command.") && !pace.refused("Home Assistant refused the command."));
  pace.want();
  for (int i = 0; i < HistoryPace::TRIES; ++i) CHECK(pace.refused("too_often"));
  CHECK(!pace.refused("too_often"));
  pace.want();
  CHECK(pace.refused(nullptr) && !pace.refused(nullptr));
}

// Issue #36: every list of names that fits the contract's 2400 bytes is kept (docs/DISPLAY.md 5), and a bell without
// names still tells how many alarms it has.
static void test_alarm_lists() {
  using Bells = std::vector<std::vector<std::string>>;
  auto digit = [](size_t i) { return static_cast<char>(i < 10 ? '0' + i : 'a' + i - 10); };
  auto load_bells = [&](const Bells &bells, bool names, size_t &an_size, size_t &a_size) {
    std::string d = "2" + nn(200) + nn(200), v, s, an, a;
    for (size_t b = 0; b < bells.size(); ++b) {
      d += "A" + nn(10) + nn(20);
      s += 'f';
      if (b) v += '|', an += ';', a += '|';
      v += std::to_string(bells[b].size());
      for (size_t i = 0; i < bells[b].size(); ++i) an += (i ? "|" : "") + bells[b][i], a += digit(i);
    }
    Attributes out = make(d, int(bells.size()), v, s);
    out.fmt = 3;
    out.p = "00000001";
    if (names) out.an = chunks(an), out.a = chunks(a);
    an_size = an.size();
    a_size = a.size();
    return out.load_doc();
  };
  auto long_names = [&](size_t count) {
    std::vector<std::string> out;
    for (size_t i = 0; i < count; ++i) out.push_back(digit(i) + std::string(23, 'x'));
    return out;
  };
  size_t an = 0, a = 0;
  // Every bell lists all its names, also after the lists came as new values of the same drawing.
  auto all_listed = [&](const Bells &bells) {
    const auto doc = load_bells(bells, true, an, a);
    CHECK(doc->issue == Issue::NONE);
    auto shown = load_bells(bells, false, an, a);
    auto nothing = [](int) {};
    take_values(*shown, *doc, MOST_AREAS, -1, nothing, nothing);
    for (const Doc *one : {doc.get(), shown.get()})
      for (size_t b = 0; b < bells.size(); ++b) {
        std::string want;
        int names = 0;
        for (const auto &name : bells[b])
          if (!name.empty()) want += (names++ ? "\n" : "") + name;
        char out[ALARM_LINES_BYTES];
        const BellList list = bell_list(*one, int(b), out, sizeof(out));
        CHECK(list.names == names && list.count == int(bells[b].size()) && want == out);
      }
  };
  all_listed({long_names(12), long_names(12)});
  CHECK(an == 599 && a == 25);
  // The longest names the frame holds: 80 in 7 bells, the last one shorter.
  Bells most(6, long_names(12));
  most.push_back(long_names(7));
  most.back().push_back("Fagy");
  all_listed(most);
  CHECK(an == 1979 && a == 86);
  // The longest list of active ones: 61 bells, whose names are all empty, so each shows its count.
  Bells empty(60, std::vector<std::string>(12));
  empty.push_back(std::vector<std::string>(11));
  all_listed(empty);
  CHECK(an == 730 && a == 791);
  const auto many = load_bells(empty, true, an, a);
  CHECK(std::strlen(many->alarm_names()) == an && std::strlen(many->alarm_active()) == a && many->alarm_active()[a - 1] == 'a');

  // Bells among other elements: each has the names of its own place among the bells, not among all elements.
  Attributes mixed = make("2" + nn(200) + nn(200) + "V" + nn(9) + nn(9) + nn(50) + "0l0" + "A" + nn(10) + nn(20) + "M" + nn(40) +
                              nn(40) + "V" + nn(9) + nn(50) + nn(50) + "0l0" + "A" + nn(10) + nn(80) + "P" + nn(60) + nn(90) + nn(40) +
                              "A" + nn(10) + nn(120), 7, "21,5|2|" "|48|1|60|1", "-fr-f-f");
  mixed.fmt = 3;
  mixed.p = "00000001";
  mixed.an = chunks("Kazán|Szivattyú|Puffer;Szűrő|Fagy;Füstgáz");
  mixed.a = chunks("02|1|0");
  const auto drawing = mixed.load_doc();
  CHECK(drawing->issue == Issue::NONE);
  const std::pair<const char *, int> wanted[] = {{"", 0}, {"Kazán\nPuffer", 2}, {"", 0}, {"", 0}, {"Fagy", 1}, {"", 0}, {"Füstgáz", 1}};
  for (int i = 0; i < 7; ++i) {
    char names[ALARM_LINES_BYTES];
    const BellList of = bell_list(*drawing, i, names, sizeof(names));
    CHECK(std::string(names) == wanted[i].first && of.count == wanted[i].second && (of.names > 0) == (of.count > 0));
  }

  // Without the lists, and with a list that cannot be read: the count of that bell only.
  char out[ALARM_LINES_BYTES];
  const auto bare = load_bells({long_names(3), {}, long_names(5)}, false, an, a);
  BellList list = bell_list(*bare, 0, out, sizeof(out));
  CHECK(list.names == 0 && list.count == 3 && !out[0]);
  list = bell_list(*bare, 1, out, sizeof(out));
  CHECK(list.names == 0 && list.count == 0);
  CHECK(bell_list(*bare, 2, out, sizeof(out)).count == 5);
  CHECK(bell_list(*bare, -1, out, sizeof(out)).count == 0 && bell_list(*bare, 3, out, sizeof(out)).count == 0);
  Attributes odd = make("2" + nn(200) + nn(200) + "V" + nn(9) + nn(9) + nn(50) + "0l0" + "A" + nn(10) + nn(20), 2, "14|14", "-f");
  odd.fmt = 3;
  odd.p = "00000001";
  odd.an = {std::string(PIECE_BYTES + 1, 'x')};
  odd.a = {"0"};
  const auto broken = odd.load_doc();
  CHECK(broken->issue == Issue::NONE && bell_list(*broken, 0, out, sizeof(out)).count == 0);
  list = bell_list(*broken, 1, out, sizeof(out));
  CHECK(list.names == 0 && list.count == 14);
  // Lists beyond the contract are dropped, never written beside the buffer.
  odd.an.assign(44, std::string(PIECE_BYTES, 'x'));
  CHECK(odd.load_doc()->alarm_names()[0] == '\0');
  odd.an.assign(43, std::string(PIECE_BYTES, 'x'));
  odd.a.assign(5, std::string(PIECE_BYTES, '0'));
  const auto full = odd.load_doc();
  CHECK(std::strlen(full->alarm_names()) == 43 * PIECE_BYTES && full->alarm_active()[0] == '\0');
}

// Issue #40: the numbers of the trend and of the setpoint.
static void test_answer_numbers() {
  // What a firmware makes of a short fraction in JSON, and what the popup shows and sends of it.
  CHECK(clean_number(21.300001144409180) == 21.3 && clean_number(0.10000000149011612) == 0.1);
  int wrong = 0;
  for (int decimals = 1, scale = 10; decimals <= 4; ++decimals, scale *= 10)
    for (int i = -99999; i <= 99999; i += 7) {
      const double want = static_cast<double>(i) / scale;
      const float near = static_cast<float>(want);
      // The nearest float and, as the reader's own arithmetic rounds too, the one on the other side of the number.
      const float other = std::nextafter(near, near < want ? 1e9f : -1e9f);
      for (float f : {near, other}) wrong += i && clean_number(f) != want;
    }
  CHECK(wrong == 0);
  // Whole numbers, and doubles of their own, are left alone.
  for (double v : {0.0, 5.0, -35.0, 16777217.0, 1e14, 21.3, 0.123456789, 21.30000114, 1e300, 1e-300}) CHECK(clean_number(v) == v);
  CHECK(std::isnan(clean_number(NAN)) && std::isinf(clean_number(INFINITY)));
  const double step = clean_number(0.1f), least = clean_number(5.0f), most = clean_number(35.0f);
  char out[128];
  double value = step_number(clean_number(21.300001144409180), 0, least, most, step);
  format_number(value, step, "°C", out, sizeof(out));
  CHECK(std::string(out) == "21.3 °C");
  value = step_number(value, 1, least, most, step);
  format_number(value, step, "°C", out, sizeof(out), ',');
  CHECK(value == 21.4 && std::string(out) == "21,4 °C");
  format_number_range(least, most, step, "°C", out, sizeof(out), ',');
  CHECK(std::string(out) == "5,0 .. 35,0 °C");

  // The decimal sign: only a comma is one, and the unit keeps its point.
  CHECK(decimal_sign(",") == ',' && decimal_sign(".") == '.' && decimal_sign("") == '.' && decimal_sign(nullptr) == '.');
  CHECK(decimal_sign(",,") == '.' && decimal_sign(";") == '.' && decimal_sign(", ") == '.');
  format_number(20.0, 1.0, "l.p", out, sizeof(out), ',');
  CHECK(std::string(out) == "20 l.p");
  format_number(-0.5, 0.5, "l.p", out, sizeof(out), ',');
  CHECK(std::string(out) == "-0,5 l.p");

  // The trend's two ends, with the decimals they need.
  auto ends = [&](double a, double b, const char *unit, char sign) {
    format_extremes(clean_number(a), clean_number(b), unit, sign, out, sizeof(out));
    return std::string(out);
  };
  CHECK(ends(0.042, 0.049, "m³/h", ',') == "min 0,042 m³/h  /  max 0,049 m³/h");
  CHECK(ends(0.042f, 0.049f, "m³/h", '.') == "min 0.042 m³/h  /  max 0.049 m³/h");
  CHECK(ends(42.1, 68.0, "°C", ',') == "min 42,1 °C  /  max 68,0 °C" && ends(42.1f, 68.0f, "°C", '.') == "min 42.1 °C  /  max 68.0 °C");
  CHECK(ends(1.512f, 1.514f, "bar", ',') == "min 1,512 bar  /  max 1,514 bar" && ends(20, 60, "%", ',') == "min 20 %  /  max 60 %");
  CHECK(ends(-3.25, 0, "", ',') == "min -3,25  /  max 0,00" && ends(0.0000001, 1, "", '.') == "min 0.000000  /  max 1.000000");
  // A long unit is cut at a character's end.
  std::string unit;
  for (int i = 0; i < 24; ++i) unit += "³";
  for (size_t size = 1; size <= sizeof(out); ++size) {
    char cut[sizeof(out)];
    format_extremes(1234567.123456, 7654321.654321, unit.c_str(), ',', cut, size);
    const std::string text = cut;
    CHECK(text.size() < size && (text.empty() || text.back() != '\xC2'));
  }
}

static void test_files() {
  const std::string en = read_file("translations/en.json"), hu = read_file("translations/hu.json");
  const std::string manifest = read_file("tessera-plugin.yaml"), code = read_file("components/hvac_drawer/hvac_display.cpp");
  CHECK(!en.empty() && !hu.empty() && !manifest.empty() && !code.empty());
  auto in_both = [&](const std::string &key) {
    const std::string quoted = "\"" + key + "\":";
    const bool found = en.find(quoted) != std::string::npos && hu.find(quoted) != std::string::npos;
    if (!found) std::printf("missing text: %s\n", key.c_str());
    CHECK(found);
  };
  for (int i = int(Issue::NO_ENTITY); i <= int(Issue::TOO_MANY); ++i) {
    in_both(issue_key(Issue(i)));
    CHECK((std::string(issue_key(Issue(i))) == "pic_bad_data") == (issue_code(Issue(i))[0] != '\0'));
  }
  // Every key the code names: the quoted words that start with one of these.
  int keys = 0;
  for (const char *start : {"\"pic_", "\"tap_", "\"select_", "\"number_", "\"alarm_", "\"trend_"})
    for (size_t at = code.find(start); at != std::string::npos; at = code.find(start, at + 1), ++keys)
      in_both(code.substr(at + 1, code.find('"', at + 1) - at - 1));
  CHECK(keys > 8);
  // Tessera's fill() puts the number where a language has "{count}".
  for (const char *file : {"translations/en.json", "translations/hu.json"}) {
    const std::string text = read_file(file);
    const size_t from = text.find("\"alarm_list_count\""), to = text.find('\n', from);
    CHECK(from != std::string::npos && text.substr(from, to - from).find("{count}") != std::string::npos);
  }

  const size_t tile = manifest.find("- id: picture\n");
  CHECK(tile != std::string::npos);
  const std::string part = manifest.substr(tile);
  CHECK(part.find("domains: [image]") != std::string::npos && part.find("pictures: 1") != std::string::npos);
  CHECK(part.find("attributes: [fmt, rev, p, n, alt, d, v, s, t, tn, an, a]") != std::string::npos);
  CHECK(manifest.find("- hvac_drawer.tap\n") != std::string::npos);
  CHECK(manifest.find("- hvac_drawer.select\n") != std::string::npos);
  CHECK(manifest.find("- hvac_drawer.set_number\n") != std::string::npos);
  CHECK(manifest.find("- hvac_drawer/number\n") != std::string::npos);
  const int memory = std::atoi(part.c_str() + part.find("memory:") + 7);
  std::printf("test_display: estimated tile memory %d B (Doc %d B), manifest %d B\n", estimated_bytes(), int(sizeof(Doc)), memory);
  CHECK(memory >= estimated_bytes() && memory <= 16384);
}

int main() {
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  test_sample();
  test_issues();
  test_grammar();
  test_capacity();
  test_text();
  test_noise();
  test_mapping();
  test_layout();
  test_live_changes();
  test_taps();
  test_marks();
  test_lag();
  test_popups();
  test_popup_code();
  test_set_values();
  test_history_pace();
  test_alarm_lists();
  test_answer_numbers();
  test_docs();
  test_files();
  {
    // fmt 3 without `p` (untinted picture) must be accepted and fall back to rev.
    Attributes a = sample();
    a.fmt = 3;
    a.p = nullptr;
    const auto d = a.load_doc();
    CHECK(d->issue == Issue::NONE);
    CHECK(std::strcmp(d->pic, d->rev) == 0);
  }
  {
    // #57: d 'T' flag '3' parses as is_number, step_number & format_number behave accurately.
    Doc doc;
    CHECK(parse_description("2b48cT0a0a1o1o3", doc) == Issue::NONE);
    CHECK(doc.tap_count == 1);
    CHECK(doc.taps[0].is_number && !doc.taps[0].is_select && !doc.taps[0].confirm);
    CHECK(number_decimals(1.0) == 0);
    CHECK(number_decimals(0.5) == 1);
    CHECK(number_decimals(0.25) == 2);
    CHECK(number_decimals(0.0001) == 4);
    CHECK(number_decimals(0.0005) == 4);
    CHECK(step_number(48.0, 1, 30.0, 65.0, 0.5) == 48.5);
    CHECK(step_number(48.0, -1, 30.0, 65.0, 0.5) == 47.5);
    CHECK(step_number(65.0, 1, 30.0, 65.0, 0.5) == 65.0);
    CHECK(step_number(30.0, -1, 30.0, 65.0, 0.5) == 30.0);
    CHECK(std::fabs(step_number(0.0, 1, 0.0, 1.0, 0.0001) - 0.0001) < 1e-9);
    CHECK(std::fabs(step_number(0.0, 1, 0.0, 1.0, 0.0005) - 0.0005) < 1e-9);
    char buf[48];
    format_number(48.5, 0.5, "\xc2\xb0""C", buf, sizeof(buf));
    CHECK(std::strcmp(buf, "48.5 \xc2\xb0""C") == 0);
    format_number(20.0, 1.0, "", buf, sizeof(buf));
    CHECK(std::strcmp(buf, "20") == 0);
    format_number(0.0001, 0.0001, "", buf, sizeof(buf));
    CHECK(std::strcmp(buf, "0.0001") == 0);
    // #29: NumberPopup uses copy_text (3-arg C-string overload) for name_ and unit_.
    char ubuf[6];  // 5 bytes + NUL
    copy_text(ubuf, sizeof(ubuf), "a\xC2\xB0" "C");
    CHECK(std::strcmp(ubuf, "a\xC2\xB0" "C") == 0);
    copy_text(ubuf, sizeof(ubuf), "ab\xC2\xB0" "CD");
    CHECK(std::strcmp(ubuf, "ab\xE2\x80\xA6") == 0);
    copy_text(ubuf, sizeof(ubuf), "a\xC2\xB0\xC2\xB0" "x");
    CHECK(std::strcmp(ubuf, "a\xE2\x80\xA6") == 0);
    char ubuf7[7];  // 6 bytes + NUL
    copy_text(ubuf7, sizeof(ubuf7), "a\xC2\xB0\xC2\xB0" "x");
    CHECK(std::strcmp(ubuf7, "a\xC2\xB0\xC2\xB0" "x") == 0);
    copy_text(ubuf7, sizeof(ubuf7), "a\xC2\xB0\xC2\xB0" "xy");
    CHECK(std::strcmp(ubuf7, "a\xC2\xB0\xE2\x80\xA6") == 0);
    // Unit-sized buffer (20 B) and nullptr / empty / zero-size safety.
    char unit[20];
    copy_text(unit, sizeof(unit), static_cast<const char *>(nullptr));
    CHECK(unit[0] == '\0');
    copy_text(unit, sizeof(unit), "");
    CHECK(unit[0] == '\0');
    copy_text(unit, sizeof(unit), "\xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0");
    CHECK(std::strcmp(unit, "\xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0\xE2\x80\xA6") == 0);
    // Malformed UTF-8 through the 3-arg overload: truncated, bad lead/cont, overlong, surrogate, control.
    copy_text(unit, sizeof(unit), "ok\xE2\x82");
    CHECK(std::strcmp(unit, "ok??") == 0);
    copy_text(unit, sizeof(unit), "\xF5\x80\xC0\xAF\xE0\x80\xAF\xED\xA0\x80");
    CHECK(std::strcmp(unit, "??????????") == 0);
    copy_text(unit, sizeof(unit), "m\t\x01" "s\x7F");
    CHECK(std::strcmp(unit, "m  s ") == 0);
    copy_text(static_cast<char *>(nullptr), 10, "abc");
    char untouched[2] = {'Z', '\0'};
    copy_text(untouched, 0, "abc");
    CHECK(untouched[0] == 'Z' && untouched[1] == '\0');

    // #30: tiny steps (< 1e-6), off-grid initial values, large ranges, and UTF-8-safe formatting.
    const double nan_v = std::numeric_limits<double>::quiet_NaN();
    const double inf_v = std::numeric_limits<double>::infinity();
    CHECK(number_decimals(0.1) == 1 && number_decimals(0.2) == 1 && number_decimals(0.3) == 1);
    CHECK(number_decimals(0.05) == 2 && number_decimals(0.01) == 2 && number_decimals(0.001) == 3);
    CHECK(number_decimals(1e-6) == 6 && number_decimals(5e-6) == 6);
    CHECK(number_decimals(1e-7) == 7 && number_decimals(5e-7) == 7);
    CHECK(number_decimals(1e-8) == 8 && number_decimals(2.5e-7) == 8);
    CHECK(number_decimals(1e-9) == 9 && number_decimals(1e-10) == MAX_NUMBER_DECIMALS);
    CHECK(number_decimals(1e10 + 0.5) == 1 && number_decimals(1e12) == 0);
    CHECK(number_decimals(0.0) == 0 && number_decimals(-0.5) == 0);
    CHECK(number_decimals(nan_v) == 0 && number_decimals(inf_v) == 0);

    CHECK(std::fabs(step_number(0.0, 1, 0.0, 1.0, 1e-7) - 1e-7) < 1e-15);
    CHECK(std::fabs(step_number(1e-7, 1, 0.0, 1.0, 1e-7) - 2e-7) < 1e-15);
    CHECK(std::fabs(step_number(1e-7, -1, 0.0, 1.0, 1e-7) - 0.0) < 1e-15);
    CHECK(std::fabs(step_number(0.0, 1, 0.0, 1.0, 5e-7) - 5e-7) < 1e-15);
    CHECK(std::fabs(step_number(0.0, 1, 0.0, 1.0, 1e-8) - 1e-8) < 1e-16);
    CHECK(std::fabs(step_number(0.0, 1, 0.0, 1.0, 1e-9) - 1e-9) < 1e-17);
    CHECK(std::fabs(step_number(0.0, 1, 0.0, 1.0, 1e-12) - 1e-12) < 1e-20);
    format_number(1e-7, 1e-7, "", buf, sizeof(buf));
    CHECK(std::strcmp(buf, "0.0000001") == 0);
    format_number(5e-7, 5e-7, "", buf, sizeof(buf));
    CHECK(std::strcmp(buf, "0.0000005") == 0);
    format_number(1e-8, 1e-8, "", buf, sizeof(buf));
    CHECK(std::strcmp(buf, "0.00000001") == 0);

    // Off-grid initial values: dir == 0 clamps without snapping to the step grid; stepping lands on adjacent grid points.
    CHECK(step_number(21.3, 0, 15.0, 30.0, 0.5) == 21.3);
    CHECK(step_number(21.3, 0, 15.0, 30.0, 1.0) == 21.3);
    CHECK(step_number(21.25, 0, 15.0, 30.0, 0.5) == 21.25);
    CHECK(step_number(10.0, 0, 15.0, 30.0, 0.5) == 15.0);
    CHECK(step_number(40.0, 0, 15.0, 30.0, 0.5) == 30.0);
    CHECK(step_number(21.3, 1, 15.0, 30.0, 0.5) == 21.5);
    CHECK(step_number(21.3, -1, 15.0, 30.0, 0.5) == 21.0);
    CHECK(step_number(21.2, 1, 15.0, 30.0, 0.5) == 21.5);
    CHECK(step_number(21.2, -1, 15.0, 30.0, 0.5) == 21.0);
    CHECK(step_number(10.0, -1, 0.0, 10.0, 3.0) == 9.0);
    CHECK(std::fabs(step_number(1e9, 1, 0.0, 2e9, 1e-6) - (1e9 + 1e-6)) < 1e-9);
    CHECK(std::isfinite(step_number(1e300, 1, 0.0, 2e300, 1e-6)));
    // R-4: large quotient stepping never stalls (e.g. step = 0.001 in [1e10, 1e11], 0.01 around 1e11, 1e-6 around 1e9).
    {
      std::mt19937_64 rng(20261222ULL);
      std::uniform_int_distribution<int64_t> pick_k(10000000000000LL, 100000000000000LL);
      for (int i = 0; i < 360; ++i) {
        const double v = static_cast<double>(pick_k(rng)) * 0.001;
        const double up = step_number(v, 1, 0.0, 2e11, 0.001);
        const double dn = step_number(v, -1, 0.0, 2e11, 0.001);
        CHECK(up > v && up <= 2e11);
        CHECK(dn < v && dn >= 0.0);
      }
      std::uniform_int_distribution<int64_t> pick_k11(10000000000000LL, 20000000000000LL);
      for (int i = 0; i < 60; ++i) {
        const double v = static_cast<double>(pick_k11(rng)) * 0.01;
        const double up = step_number(v, 1, 0.0, 3e11, 0.01);
        const double dn = step_number(v, -1, 0.0, 3e11, 0.01);
        CHECK(up > v && up <= 3e11);
        CHECK(dn < v && dn >= 0.0);
      }
      std::uniform_int_distribution<int64_t> pick_k9(1000000000000000LL, 2000000000000000LL);
      for (int i = 0; i < 60; ++i) {
        const double v = static_cast<double>(pick_k9(rng)) * 1e-6;
        const double up = step_number(v, 1, 0.0, 3e9, 1e-6);
        const double dn = step_number(v, -1, 0.0, 3e9, 1e-6);
        CHECK(up > v && up <= 3e9);
        CHECK(dn < v && dn >= 0.0);
      }
      // Progress safeguard when step is below half a ULP of current, while still clamping at bounds.
      CHECK(step_number(1e16, 1, 0.0, 2e16, 1.0) > 1e16 && step_number(1e16, 1, 0.0, 2e16, 1.0) <= 2e16);
      CHECK(step_number(1e16, -1, 0.0, 2e16, 1.0) < 1e16 && step_number(1e16, -1, 0.0, 2e16, 1.0) >= 0.0);
      CHECK(step_number(2e16, 1, 0.0, 2e16, 1.0) == 2e16);
      CHECK(step_number(0.0, -1, 0.0, 2e16, 1.0) == 0.0);
    }
    // R-4: format_decimals avoids spurious noisy decimals at >= 1e14 while preserving genuine off-grid precision.
    CHECK(format_decimals(1e14, 1.0) == 0);
    CHECK(format_decimals(1e14, 0.001) == 3);
    CHECK(format_decimals(std::nextafter(1e14, 2e14), 1.0) == 0);
    CHECK(format_decimals(std::nextafter(1e14, 0.0), 1.0) == 0);
    CHECK(format_decimals(std::nextafter(1e14, 2e14), 0.1) == 1);
    CHECK(format_decimals(1e14 + 0.5, 1.0) == 1);
    CHECK(format_decimals(1e15, 1.0) == 0);
    CHECK(format_decimals(std::nextafter(1e15, 2e15), 1.0) == 0);
    CHECK(format_decimals(21.3, 0.5) == 1 && format_decimals(21.25, 0.5) == 2);
    CHECK(format_decimals(1.23456789, 1e-8) == 8 && format_decimals(1.23456789, 1.0) == 8);
    format_number(1e14, 0.001, "", buf, sizeof(buf));
    CHECK(std::strcmp(buf, "100000000000000.000") == 0);
    format_number(std::nextafter(1e14, 2e14), 1.0, "", buf, sizeof(buf));
    CHECK(std::strcmp(buf, "100000000000000") == 0);
    format_number(21.3, 1.0, "\xC2\xB0" "C", buf, sizeof(buf));
    CHECK(std::strcmp(buf, "21.3 \xC2\xB0" "C") == 0);
    format_number(21.25, 0.5, "\xC2\xB0" "C", buf, sizeof(buf));
    CHECK(std::strcmp(buf, "21.25 \xC2\xB0" "C") == 0);
    format_number(2.77e-17, 0.1, "", buf, sizeof(buf));
    CHECK(std::strcmp(buf, "0.0") == 0);
    format_number(-0.0, 0.5, "", buf, sizeof(buf));
    CHECK(std::strcmp(buf, "0.0") == 0);

    // UTF-8-safe formatting and range buffers for extreme magnitudes and multi-byte units.
    auto valid_utf8 = [](const char *s) {
      for (const char *p = s; *p;) {
        const int len = utf8_len(p);
        if (len <= 0) return false;
        p += len;
      }
      return true;
    };
    const char *unit12 = "\xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0";  // 12-byte UTF-8 unit
    char small32[32];
    format_number(1e11, 1e-6, unit12, small32, sizeof(small32));
    CHECK(valid_utf8(small32));
    CHECK(std::strcmp(small32, "100000000000.000000 \xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0\xE2\x80\xA6") == 0);
    char wide64[64];
    format_number(1e11, 1e-6, unit12, wide64, sizeof(wide64));
    CHECK(valid_utf8(wide64));
    CHECK(std::strcmp(wide64, "100000000000.000000 \xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0") == 0);

    // Every tiny buffer size stays NUL-terminated, valid UTF-8, and never leaves a dangling trailing space.
    for (size_t sz : {size_t(1), size_t(2), size_t(5), size_t(6), size_t(7), size_t(8), size_t(9), size_t(10), size_t(12)}) {
      std::unique_ptr<char[]> tiny(new char[sz]);
      format_number(12.5, 0.5, "\xC2\xB0" "C", tiny.get(), sz);
      CHECK(std::memchr(tiny.get(), 0, sz) != nullptr);
      CHECK(valid_utf8(tiny.get()));
      const size_t nlen = std::strlen(tiny.get());
      CHECK(nlen == 0 || tiny[nlen - 1] != ' ');
    }
    char tiny8[8], tiny9[9];
    format_number(12.5, 0.5, "\xC2\xB0" "C", tiny8, sizeof(tiny8));
    CHECK(std::strcmp(tiny8, "12.5") == 0);
    format_number(12.5, 0.5, "\xC2\xB0" "C", tiny9, sizeof(tiny9));
    CHECK(std::strcmp(tiny9, "12.5 \xC2\xB0" "C") == 0);

    // Extreme magnitudes and non-finite inputs never overflow buffers.
    format_number(1e300, 1e-6, "\xC2\xB0" "C", wide64, sizeof(wide64));
    CHECK(valid_utf8(wide64) && std::strstr(wide64, "\xC2\xB0" "C") != nullptr);
    format_number(nan_v, 0.5, "\xC2\xB0" "C", wide64, sizeof(wide64));
    CHECK(wide64[0] == '\0');
    format_number(inf_v, 0.5, "\xC2\xB0" "C", wide64, sizeof(wide64));
    CHECK(wide64[0] == '\0');
    format_number(12.5, 0.5, "C", static_cast<char *>(nullptr), 16);
    format_number(12.5, 0.5, "C", untouched, 0);
    CHECK(untouched[0] == 'Z' && untouched[1] == '\0');

    // Range formatting: full large range fits in 128 B; forced small buffers stay valid UTF-8.
    char range128[128];
    format_number_range(0.0, 1e11, 1e-6, unit12, range128, sizeof(range128));
    CHECK(valid_utf8(range128));
    CHECK(std::strcmp(range128, "0.000000 .. 100000000000.000000 \xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0\xC2\xB0") == 0);
    for (size_t sz : {size_t(1), size_t(6), size_t(16), size_t(28), size_t(40), size_t(44)}) {
      std::unique_ptr<char[]> rtiny(new char[sz]);
      format_number_range(0.0, 1e11, 1e-6, unit12, rtiny.get(), sz);
      CHECK(std::memchr(rtiny.get(), 0, sz) != nullptr);
      CHECK(valid_utf8(rtiny.get()));
    }
    format_number_range(nan_v, 10.0, 1.0, "C", range128, sizeof(range128));
    CHECK(range128[0] == '\0');
    format_number_range(0.0, 10.0, 1.0, "C", static_cast<char *>(nullptr), 16);
    format_number_range(0.0, 10.0, 1.0, "C", untouched, 0);
    CHECK(untouched[0] == 'Z' && untouched[1] == '\0');
  }
  if (g_failures) {
    std::printf("test_display: %d of %d checks FAILED\n", g_failures, g_checks);
    return EXIT_FAILURE;
  }
  std::printf("test_display: all %d checks passed\n", g_checks);
  return EXIT_SUCCESS;
}
