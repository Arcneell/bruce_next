#pragma once

#include <cstdint>

#include "theme.h"

// 1-bit 16x16 tool icons. Bit 15 of each row is the leftmost pixel.
namespace ui {

namespace icon_detail {
// Turns a 16-character row of '#' (on) and '.' (off) into bits; a row of any other length fails to compile.
constexpr uint16_t row(const char (&s)[17]) {
    uint16_t v = 0;
    for (int i = 0; i < 16; i++) v = static_cast<uint16_t>((v << 1) | (s[i] == '#' ? 1 : 0));
    return v;
}
} // namespace icon_detail

#define OCHO_ICON_ROW(s) icon_detail::row(s)

constexpr uint16_t kToolIcons[kToolCount][16] = {
    // Sub-GHz: three waves
    {OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW(".##......##....."),
     OCHO_ICON_ROW("#..#....#..#...."),
     OCHO_ICON_ROW("....#..#....#..#"),
     OCHO_ICON_ROW(".....##......##."),
     OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW(".##......##....."),
     OCHO_ICON_ROW("#..#....#..#...."),
     OCHO_ICON_ROW("....#..#....#..#"),
     OCHO_ICON_ROW(".....##......##."),
     OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW(".##......##....."),
     OCHO_ICON_ROW("#..#....#..#...."),
     OCHO_ICON_ROW("....#..#....#..#"),
     OCHO_ICON_ROW(".....##......##."),
     OCHO_ICON_ROW("................")},
    // NRF24: bolt
    {OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW(".........####..."),
     OCHO_ICON_ROW("........####...."),
     OCHO_ICON_ROW(".......####....."),
     OCHO_ICON_ROW("......####......"),
     OCHO_ICON_ROW(".....####......."),
     OCHO_ICON_ROW("....##########.."),
     OCHO_ICON_ROW("....#########..."),
     OCHO_ICON_ROW("........####...."),
     OCHO_ICON_ROW(".......####....."),
     OCHO_ICON_ROW("......####......"),
     OCHO_ICON_ROW(".....####......."),
     OCHO_ICON_ROW("....###........."),
     OCHO_ICON_ROW("...##..........."),
     OCHO_ICON_ROW("..#............."),
     OCHO_ICON_ROW("................")},
    // LoRa: broadcast ((o))
    {OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW("..#..........#.."),
     OCHO_ICON_ROW(".#...#....#...#."),
     OCHO_ICON_ROW(".#..#......#..#."),
     OCHO_ICON_ROW("#..#...##...#..#"),
     OCHO_ICON_ROW("#..#..####..#..#"),
     OCHO_ICON_ROW("#..#..####..#..#"),
     OCHO_ICON_ROW("#..#...##...#..#"),
     OCHO_ICON_ROW(".#..#......#..#."),
     OCHO_ICON_ROW(".#...#....#...#."),
     OCHO_ICON_ROW("..#..........#.."),
     OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW("................")},
    // GPS: map pin
    {OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW(".....######....."),
     OCHO_ICON_ROW("....##....##...."),
     OCHO_ICON_ROW("...##......##..."),
     OCHO_ICON_ROW("...#...##...#..."),
     OCHO_ICON_ROW("...#..####..#..."),
     OCHO_ICON_ROW("...#..####..#..."),
     OCHO_ICON_ROW("...#...##...#..."),
     OCHO_ICON_ROW("...##......##..."),
     OCHO_ICON_ROW("....##....##...."),
     OCHO_ICON_ROW(".....##..##....."),
     OCHO_ICON_ROW("......####......"),
     OCHO_ICON_ROW(".......##......."),
     OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW("....########...."),
     OCHO_ICON_ROW("................")},
    // WiFi: fan
    {OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW(".....######....."),
     OCHO_ICON_ROW("...##......##..."),
     OCHO_ICON_ROW("..#..........#.."),
     OCHO_ICON_ROW(".#............#."),
     OCHO_ICON_ROW("#....######....#"),
     OCHO_ICON_ROW("...##......##..."),
     OCHO_ICON_ROW("..#..........#.."),
     OCHO_ICON_ROW("......####......"),
     OCHO_ICON_ROW(".....#....#....."),
     OCHO_ICON_ROW("....#......#...."),
     OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW(".......##......."),
     OCHO_ICON_ROW(".......##......."),
     OCHO_ICON_ROW("................")},
    // BLE: rune
    {OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW(".......##......."),
     OCHO_ICON_ROW(".......###......"),
     OCHO_ICON_ROW(".......####....."),
     OCHO_ICON_ROW("...##..##.##...."),
     OCHO_ICON_ROW("....##.####....."),
     OCHO_ICON_ROW(".....#####......"),
     OCHO_ICON_ROW("......###......."),
     OCHO_ICON_ROW("......###......."),
     OCHO_ICON_ROW(".....#####......"),
     OCHO_ICON_ROW("....##.####....."),
     OCHO_ICON_ROW("...##..##.##...."),
     OCHO_ICON_ROW(".......####....."),
     OCHO_ICON_ROW(".......###......"),
     OCHO_ICON_ROW(".......##......."),
     OCHO_ICON_ROW("................")},
    // IR: remote with rays
    {OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW("...#...##...#..."),
     OCHO_ICON_ROW("....#......#...."),
     OCHO_ICON_ROW(".....#.##.#....."),
     OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW(".....######....."),
     OCHO_ICON_ROW(".....######....."),
     OCHO_ICON_ROW(".....#....#....."),
     OCHO_ICON_ROW(".....#.##.#....."),
     OCHO_ICON_ROW(".....#.##.#....."),
     OCHO_ICON_ROW(".....#....#....."),
     OCHO_ICON_ROW(".....#.#..#....."),
     OCHO_ICON_ROW(".....#....#....."),
     OCHO_ICON_ROW(".....#..#.#....."),
     OCHO_ICON_ROW(".....######....."),
     OCHO_ICON_ROW("................")},
    // BadUSB: keyboard on a cable
    {OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW("......####......"),
     OCHO_ICON_ROW(".......##......."),
     OCHO_ICON_ROW(".......##......."),
     OCHO_ICON_ROW(".##############."),
     OCHO_ICON_ROW("#..............#"),
     OCHO_ICON_ROW("#.#.#.#.#.#.#..#"),
     OCHO_ICON_ROW("#..............#"),
     OCHO_ICON_ROW("#..#.#.#.#.#.#.#"),
     OCHO_ICON_ROW("#..............#"),
     OCHO_ICON_ROW("#...########...#"),
     OCHO_ICON_ROW("#..............#"),
     OCHO_ICON_ROW(".##############."),
     OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW("................")},
    // Settings: gear
    {OCHO_ICON_ROW("................"),
     OCHO_ICON_ROW("......####......"),
     OCHO_ICON_ROW("..##..####..##.."),
     OCHO_ICON_ROW("..############.."),
     OCHO_ICON_ROW("...##########..."),
     OCHO_ICON_ROW("...##########..."),
     OCHO_ICON_ROW("...###....###..."),
     OCHO_ICON_ROW(".#####....#####."),
     OCHO_ICON_ROW(".#####....#####."),
     OCHO_ICON_ROW("...###....###..."),
     OCHO_ICON_ROW("...##########..."),
     OCHO_ICON_ROW("...##########..."),
     OCHO_ICON_ROW("..############.."),
     OCHO_ICON_ROW("..##..####..##.."),
     OCHO_ICON_ROW("......####......"),
     OCHO_ICON_ROW("................")},
};

#undef OCHO_ICON_ROW

constexpr bool iconBit(ToolId id, int x, int y) {
    return (kToolIcons[static_cast<int>(id)][y] >> (15 - x)) & 1;
}

} // namespace ui
