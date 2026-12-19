#!/usr/bin/env python3
"""Draws the two test pictures of this plugin and writes the matching C++ scene table.

Usage:
    python3 rajzol.py --card <ha-hvac-drawer.js> --fonts <folder with Roboto-400.ttf and Roboto-700.ttf>
    python3 rajzol.py --scene-only          # only ../components/hvac_picture_test/scene.h

--card is the built HVAC Drawer card (dist/ha-hvac-drawer.js of the ha-hvac-drawer repository, MIT); its own symbols
and pipes are the drawing. Everything in SCENE is invented. Needs Playwright with Chromium, and no network.
"""
import argparse
import base64
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
HEADER = HERE.parent / 'components' / 'hvac_picture_test' / 'scene.h'

W, H = 1228, 685        # the expected inner size of a full-page tile on a 1280x800 glass
PIPE = 9                # pipe width
HOP = 13                # radius of the bridge where two pipes cross

LOOKS = {
    'sotet': {'card': '#1A1A1A', 'ink': '#DADADA', 'muted': '#999999'},
    'vilagos': {'card': '#FFFFFF', 'ink': '#1B1B1B', 'muted': '#616161'},
}

SYMBOLS = [
    ('hp', 'heat_pump_monoblock', 110, 250, 1.5),
    ('boiler', 'boiler_gas', 100, 520, 1.4),
    ('tank', 'buffer_tank', 420, 380, 1.6),
    ('pump', 'pump', 580, 332, 1.3),
    ('rad', 'radiator', 1010, 120, 1.7),
    ('floor', 'floor_heating', 1010, 330, 2.0),
    ('coil', 'heating_coil', 1010, 545, 1.4),
]
# Where a symbol's own thin lead or loose stub would stand between the pipe and its casing: the picture's columns its
# drawing is kept to. The pipes run on to there at full width.
KEEP = {'rad': (961, 1059), 'floor': (946, W)}
# Pipes in flow direction: medium, flowing in the test, points (horizontal and vertical runs only).
PIPES = [
    ('supply', 1, [(200, 232), (300, 232), (300, 332), (356, 332)]),
    ('return', 1, [(356, 428), (260, 428), (260, 268), (200, 268)]),
    ('supply', 0, [(156, 492), (300, 492), (300, 332)]),
    ('return', 0, [(260, 428), (260, 548), (156, 548)]),
    ('supply', 1, [(484, 332), (554, 332)]),
    ('supply', 1, [(606, 332), (740, 332)]),
    ('supply', 1, [(740, 332), (740, 120), (963, 120)]),
    ('supply', 1, [(740, 310), (948, 310)]),
    ('supply', 0, [(740, 332), (740, 545), (982, 545)]),
    ('return', 1, [(1057, 120), (1160, 120), (1160, 630), (560, 630), (560, 428), (484, 428)]),
    ('return', 0, [(1038, 545), (1160, 545)]),
    ('return', 1, [(948, 350), (820, 350), (820, 630)]),
]
HOPS = [(300, 428), (260, 492), (820, 545)]      # a horizontal run bridges a vertical one
ARROWS = [(300, 282, 0, 1), (260, 360, 0, -1), (673, 332, 1, 0), (740, 220, 0, -1), (850, 310, 1, 0),
          (1160, 400, 0, 1), (1000, 630, -1, 0), (560, 520, 0, -1), (820, 450, 0, 1)]
CAPTIONS = [(110, 182, 'Hőszivattyú'), (100, 458, 'Kazán'), (420, 278, 'Puffer'), (580, 374, 'Szivattyú'),
            (1010, 78, 'Radiátor'), (1010, 282, 'Padlófűtés'), (1010, 620, 'Légfűtő')]
CROSSES = [(20, 20), (1207, 20), (20, 664), (1207, 664), (640, 478)]
# Live chips: x, y, medium bar (0 none, 1 supply, 2 return), caption key, first value, unit, changes every second.
CHIP_W, CHIP_H = 128, 76
CHIPS = [
    (40, 322, 0, 'power', 18, 'kW', 1), (40, 590, 0, 'power', 0, 'kW', 0), (224, 148, 1, 'supply', 386, 'C', 1),
    (356, 180, 0, 'tank_top', 486, 'C', 1), (356, 486, 0, 'tank_bottom', 331, 'C', 0),
    (516, 204, 0, 'speed', 62, '%', 1), (600, 384, 1, 'supply', 352, 'C', 1), (572, 546, 2, 'return', 304, 'C', 1),
    (946, 166, 0, 'room', 215, 'C', 0), (946, 382, 0, 'room', 223, 'C', 0), (838, 462, 0, 'air', 189, 'C', 0),
    (768, 136, 1, 'supply', 351, 'C', 1), (768, 222, 0, 'outdoor', 42, 'C', 0),
]
MARKS = [(204, 190), (161, 462), (616, 300), (1095, 286)]
# The small values: a grid of 3 x 7 in the free room at the top.
SMALL = {'x': 510, 'y': 34, 'cols': 3, 'rows': 7, 'dx': 74, 'dy': 23}
# The sharpness panel, and where the live copy of its 14 px line goes.
PANEL = (190, 568, 350, 108)
SAMPLE = 'Éles szöveg: Őű 0123456789 °C'
SAMPLE_LIVE = (200, 654)


def page_html(card, fonts, look):
    font = lambda w: base64.b64encode((fonts / f'Roboto-{w}.ttf').read_bytes()).decode()
    data = json.dumps(dict(W=W, H=H, PIPE=PIPE, HOP=HOP, T=LOOKS[look], SYMBOLS=SYMBOLS, PIPES=PIPES, HOPS=HOPS,
                           CAPTIONS=CAPTIONS, CROSSES=CROSSES, PANEL=PANEL, KEEP=KEEP, SAMPLE=SAMPLE), ensure_ascii=False)
    faces = ''.join(f'@font-face{{font-family:R;font-weight:{w};src:url(data:font/ttf;base64,{font(w)})}}' for w in (400, 700))
    return f'''<!doctype html><meta charset="utf-8"><style>{faces}
body{{margin:0;width:{W}px;height:{H}px;background:{LOOKS[look]["card"]};overflow:hidden}}
svg.o{{position:absolute;left:0;top:0;font-family:R}}</style><body></body>
<script>{card.read_text(encoding="utf-8")}</script><script>const D={data};{PAGE_JS}</script>'''


PAGE_JS = r'''
(async () => {
  await Promise.all([400, 700].map(w => document.fonts.load(w + " 16px R", "Aőű°")));
  const {T} = D, sgn = Math.sign;
  const arc = (x, y, d, from = 0, to = 180, n = 14) => Array.from({length: n + 1}, (_, i) => {
    const a = Math.PI * (from + (to - from) * i / n) / 180;
    return [x - d * D.HOP * Math.cos(a), y - D.HOP * Math.sin(a)];
  });
  const pipes = [];
  const add = (medium, points, width, color) =>
    pipes.push({id: "p" + pipes.length, medium, points, width, ...(color ? {color} : {})});
  const shared = (p, v) => D.PIPES.some(q => q !== p && q[2].some((b, k) => {
    if (!k) return b[0] === v[0] && b[1] === v[1];
    const a = q[2][k - 1];
    return Math.min(a[0], b[0]) <= v[0] && v[0] <= Math.max(a[0], b[0]) && Math.min(a[1], b[1]) <= v[1] && v[1] <= Math.max(a[1], b[1]);
  }));
  const bridges = [];
  for (const p of D.PIPES) {
    const src = p[2].map(v => [...v]), g = D.PIPE / 2;
    // An end on another pipe runs on by half a width, so the joint has no notch.
    for (const [i, j] of [[0, 1], [src.length - 1, src.length - 2]])
      if (shared(p, p[2][i])) for (const a of [0, 1]) src[i][a] += sgn(p[2][i][a] - p[2][j][a]) * g;
    let run = [src[0]];
    src.slice(1).forEach((b, k) => {
      const a = src[k], d = sgn(b[0] - a[0]);
      if (a[1] === b[1]) for (const h of D.HOPS.filter(h => h[1] === a[1] && (h[0] - a[0]) * (h[0] - b[0]) < 0)) {
        run.push([h[0] - D.HOP * d, h[1]]); add(p[0], run, D.PIPE); run = [[h[0] + D.HOP * d, h[1]]];
        bridges.push([p[0], h]);
      }
      run.push(b);
    });
    add(p[0], run, D.PIPE);
  }
  for (const [medium, h] of bridges) {
    add(medium, arc(h[0], h[1], 1, 40, 140), D.PIPE + 7, T.card);
    add(medium, [[h[0] - D.HOP - 3, h[1]], ...arc(h[0], h[1], 1), [h[0] + D.HOP + 3, h[1]]], D.PIPE);
  }
  const el = document.createElement("hvac-drawer-card");
  Object.assign(el.style, {position: "absolute", left: 0, top: 0, width: D.W + "px", height: D.H + "px"});
  // Neutral casings: no colour in the picture that could be read as a state.
  const vars = {"--card-background-color": T.card, "--ha-card-background": T.card, "--ha-card-border-width": "0px",
    "--ha-card-border-radius": "0", "--primary-text-color": T.ink, "--secondary-text-color": "#98a2ad",
    "--hd-symbol-m-hot": "#a9b3be", "--hd-symbol-m-warm": "#98a3af", "--hd-symbol-m-amber": "#8793a0",
    "--hd-symbol-m-cool": "#768290", "--hd-symbol-m-cyan": "#98a2ad"};
  for (const k in vars) el.style.setProperty(k, vars[k]);
  el.setConfig({type: "custom:hvac-drawer-card", schema: 1, canvas: {width: D.W, height: D.H, background: "none"},
    options: {symbol_style: "modern", animations: false}, pipes,
    symbols: D.SYMBOLS.map(([id, type, x, y, scale]) => ({id, type, x, y, scale}))});
  document.body.appendChild(el);
  el.hass = {states: {}, language: "hu", locale: {language: "hu"}};
  const svg = el.shadowRoot.querySelector("svg.canvas");
  for (const [id] of D.SYMBOLS) svg.querySelector(`[data-id="${id}"]`).setAttribute("data-look", "stopped");
  for (const [id, , x, , scale] of D.SYMBOLS) if (D.KEEP[id]) {
    const [from, to] = D.KEEP[id].map(v => (v - x) / scale), art = svg.querySelector(`[data-id="${id}"] .art`);
    art.insertAdjacentHTML("beforebegin", `<clipPath id="keep-${id}"><rect x="${from * scale}" y="-400" width="${(to - from) * scale}" height="800"/></clipPath>`);
    const g = document.createElementNS("http://www.w3.org/2000/svg", "g");
    g.setAttribute("clip-path", `url(#keep-${id})`);
    art.replaceWith(g);
    g.appendChild(art);
  }

  let o = "";
  for (const [x, y, t] of D.CAPTIONS)
    o += `<text x="${x}" y="${y}" font-size="16" font-weight="700" text-anchor="middle" fill="${T.muted}">${t}</text>`;
  const px = (x, y, w, h, c) => { o += `<rect x="${x}" y="${y}" width="${w}" height="${h}" fill="${c}" shape-rendering="crispEdges"/>`; };
  // Calibration crosses: one pixel wide, 33 long; the live ones are 17 long and lie on the middle of these.
  for (const [x, y] of D.CROSSES) { px(x - 16, y, 33, 1, T.ink); px(x, y - 16, 1, 33, T.ink); }
  // The sharpness panel: lines of 1 and 2 px in ink, red and blue, then the same words in three sizes.
  const [X, Y, PW, PH] = D.PANEL;
  px(X, Y, PW, 1, T.muted); px(X, Y + PH - 1, PW, 1, T.muted); px(X, Y, 1, PH, T.muted); px(X + PW - 1, Y, 1, PH, T.muted);
  let gx = X + 10;
  for (const c of [T.ink, "#F44336", "#0A93D2"]) for (const w of [1, 2]) {
    for (let i = 0; i < 48; i += 2 * w) px(gx + i, Y + 8, w, 14, c);
    gx += 55;
  }
  o += `<text x="${X + 10}" y="${Y + 37}" font-size="12" fill="${T.ink}">${D.SAMPLE} (12)</text>`;
  o += `<text x="${X + 10}" y="${Y + 57}" font-size="16" fill="${T.ink}">${D.SAMPLE} (16)</text>`;
  o += `<text x="${X + 10}" y="${Y + 78}" font-size="14" fill="${T.ink}">${D.SAMPLE} (14)</text>`;
  document.body.insertAdjacentHTML("beforeend", `<svg class="o" width="${D.W}" height="${D.H}">${o}</svg>`);
  window.done = 1;
})().catch(e => { window.failed = String(e.stack || e); window.done = 1; });
'''


def scene_header():
    """SCENE as constant tables, so the picture and the live layer come from the same numbers."""
    points, pipes = [], []
    for _, flow, pts in PIPES:
        if flow:
            pipes.append(f'    {{{len(points)}, {len(pts)}}},')
            points += pts
    rows = lambda items, make: '\n'.join(f'    {{{make(i)}}},' for i in items)
    caption = {k: f'"chip_{k}"' for k in {c[3] for c in CHIPS}}
    return f'''#pragma once

// Written by kep/rajzol.py; do not edit by hand. The invented scene in the picture's own pixels.
#include <cstdint>

namespace hvac_picture_test {{

constexpr int PIC_W = {W}, PIC_H = {H};
constexpr int PIPE_PX = {PIPE};

struct Pt {{
  int16_t x, y;
}};
struct FlowPath {{
  uint8_t first, count;  // its points in FLOW_POINTS, in flow direction
}};
struct Arrow {{
  int16_t x, y;
  int8_t dx, dy;
}};
struct Chip {{
  int16_t x, y;
  uint8_t medium;        // the bar at its left: 0 none, 1 supply, 2 return
  const char *caption;   // text key
  int16_t value;         // tenths, or whole for '%'
  char unit;             // 'C' degrees, 'k' kW, '%'
  bool fast;             // changes every second
}};

constexpr Pt FLOW_POINTS[] = {{
{rows(points, lambda p: f'{p[0]}, {p[1]}')}
}};
constexpr FlowPath FLOW_PATHS[] = {{
{chr(10).join(pipes)}
}};
constexpr Pt HOPS[] = {{
{rows(HOPS, lambda p: f'{p[0]}, {p[1]}')}
}};
constexpr Arrow ARROWS[] = {{
{rows(ARROWS, lambda a: ', '.join(map(str, a)))}
}};
constexpr Pt CROSSES[] = {{
{rows(CROSSES, lambda p: f'{p[0]}, {p[1]}')}
}};
constexpr Pt MARKS[] = {{
{rows(MARKS, lambda p: f'{p[0]}, {p[1]}')}
}};
constexpr int CHIP_W = {CHIP_W}, CHIP_H = {CHIP_H};
constexpr Chip CHIPS[] = {{
{rows(CHIPS, lambda c: f"{c[0]}, {c[1]}, {c[2]}, {caption[c[3]]}, {c[4]}, '{c[5][0]}', {'true' if c[6] else 'false'}")}
}};
constexpr int SMALL_X = {SMALL['x']}, SMALL_Y = {SMALL['y']}, SMALL_DX = {SMALL['dx']}, SMALL_DY = {SMALL['dy']};
constexpr int SMALL_COLS = {SMALL['cols']}, SMALL_ROWS = {SMALL['rows']};
constexpr Pt SAMPLE_AT = {{{SAMPLE_LIVE[0]}, {SAMPLE_LIVE[1]}}};  // under the picture's own 14 px line

template <typename T, int N> constexpr int count_of(const T (&)[N]) {{ return N; }}

}}  // namespace hvac_picture_test
'''


def main():
    args = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    args.add_argument('--card', type=Path)
    args.add_argument('--fonts', type=Path)
    args.add_argument('--scene-only', action='store_true')
    a = args.parse_args()
    HEADER.write_text(scene_header(), encoding='utf-8')
    if a.scene_only:
        return
    if not a.card or not a.fonts:
        args.error('--card and --fonts are needed for the pictures')
    from playwright.sync_api import sync_playwright
    with sync_playwright() as p:
        browser = p.chromium.launch()
        for look in LOOKS:
            page = browser.new_context(viewport={'width': W, 'height': H}, offline=True).new_page()
            page.set_content(page_html(a.card, a.fonts, look))
            page.wait_for_function('window.done')
            failed = page.evaluate('window.failed')
            if failed:
                raise SystemExit(failed)
            page.screenshot(path=str(HERE / f'{look}.png'))
        browser.close()


if __name__ == '__main__':
    main()
