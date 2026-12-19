#pragma once

// Written by kep/rajzol.py; do not edit by hand. The invented scene in the picture's own pixels.
#include <cstdint>

namespace hvac_picture_test {

constexpr int PIC_W = 1228, PIC_H = 685;
constexpr int PIPE_PX = 9;

struct Pt {
  int16_t x, y;
};
struct FlowPath {
  uint8_t first, count;  // its points in FLOW_POINTS, in flow direction
};
struct Arrow {
  int16_t x, y;
  int8_t dx, dy;
};
struct Chip {
  int16_t x, y;
  uint8_t medium;        // the bar at its left: 0 none, 1 supply, 2 return
  const char *caption;   // text key
  int16_t value;         // tenths, or whole for '%'
  char unit;             // 'C' degrees, 'k' kW, '%'
  bool fast;             // changes every second
};

constexpr Pt FLOW_POINTS[] = {
    {200, 232},
    {300, 232},
    {300, 332},
    {356, 332},
    {356, 428},
    {260, 428},
    {260, 268},
    {200, 268},
    {484, 332},
    {554, 332},
    {606, 332},
    {740, 332},
    {740, 332},
    {740, 120},
    {963, 120},
    {740, 310},
    {948, 310},
    {1057, 120},
    {1160, 120},
    {1160, 630},
    {560, 630},
    {560, 428},
    {484, 428},
    {948, 350},
    {820, 350},
    {820, 630},
};
constexpr FlowPath FLOW_PATHS[] = {
    {0, 4},
    {4, 4},
    {8, 2},
    {10, 2},
    {12, 3},
    {15, 2},
    {17, 6},
    {23, 3},
};
constexpr Pt HOPS[] = {
    {300, 428},
    {260, 492},
    {820, 545},
};
constexpr Arrow ARROWS[] = {
    {300, 282, 0, 1},
    {260, 360, 0, -1},
    {673, 332, 1, 0},
    {740, 220, 0, -1},
    {850, 310, 1, 0},
    {1160, 400, 0, 1},
    {1000, 630, -1, 0},
    {560, 520, 0, -1},
    {820, 450, 0, 1},
};
constexpr Pt CROSSES[] = {
    {20, 20},
    {1207, 20},
    {20, 664},
    {1207, 664},
    {640, 478},
};
constexpr Pt MARKS[] = {
    {204, 190},
    {161, 462},
    {616, 300},
    {1095, 286},
};
constexpr int CHIP_W = 128, CHIP_H = 76;
constexpr Chip CHIPS[] = {
    {40, 322, 0, "chip_power", 18, 'k', true},
    {40, 590, 0, "chip_power", 0, 'k', false},
    {224, 148, 1, "chip_supply", 386, 'C', true},
    {356, 180, 0, "chip_tank_top", 486, 'C', true},
    {356, 486, 0, "chip_tank_bottom", 331, 'C', false},
    {516, 204, 0, "chip_speed", 62, '%', true},
    {600, 384, 1, "chip_supply", 352, 'C', true},
    {572, 546, 2, "chip_return", 304, 'C', true},
    {946, 166, 0, "chip_room", 215, 'C', false},
    {946, 382, 0, "chip_room", 223, 'C', false},
    {838, 462, 0, "chip_air", 189, 'C', false},
    {768, 136, 1, "chip_supply", 351, 'C', true},
    {768, 222, 0, "chip_outdoor", 42, 'C', false},
};
constexpr int SMALL_X = 510, SMALL_Y = 34, SMALL_DX = 74, SMALL_DY = 23;
constexpr int SMALL_COLS = 3, SMALL_ROWS = 7;
constexpr Pt SAMPLE_AT = {200, 654};  // under the picture's own 14 px line

template <typename T, int N> constexpr int count_of(const T (&)[N]) { return N; }

}  // namespace hvac_picture_test
