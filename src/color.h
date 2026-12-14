#pragma once
#include <cstdint>
namespace DoomBoard {
constexpr uint16_t toRgb565(uint32_t rgb) {
    return uint16_t(((rgb >> 8) & 0xf800) | ((rgb >> 5) & 0x07e0) | ((rgb >> 3) & 0x001f));
}
// HSTX lane 2 (red) reads bits 7:5, lane 1 (green) bits 4:2,
// lane 0 (blue) bits 1:0. Input from doomgeneric is 0x00RRGGBB.
constexpr uint8_t toRgb332(uint32_t rgb) {
    return uint8_t(((rgb >> 16) & 0xe0) | ((rgb >> 11) & 0x1c) | ((rgb >> 6) & 0x03));
}
} // namespace DoomBoard
