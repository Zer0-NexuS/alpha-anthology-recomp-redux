#pragma once

#include "video_geometry.h"
#include <cstdint>

namespace alpha::hyper_max_hud {

#define ALPHA_METER_INLINE inline
#define ALPHA_METER_UINT unsigned
#include "saturn/max_yellow_fill.inc"
#undef ALPHA_METER_UINT
#undef ALPHA_METER_INLINE

inline constexpr int rows = 40;
inline constexpr int fillTop = 18;
inline constexpr int fillBottom = 24;
inline constexpr int portraitWidth = 32;
inline constexpr int leftTimer = 176;
inline constexpr int lifeWidth = leftTimer - portraitWidth;

// Pixel boundaries. Only the space between each badge and the timer grows.
inline int wideBoundary(int x) {
    const bool right = x > sourceWidth / 2;
    if (right) x = sourceWidth - x;
    int column = x;
    if (x >= leftTimer) column += wideSide;
    else if (x > portraitWidth) column += ((x - portraitWidth) * wideSide) / lifeWidth;
    return right ? wideWidth - column : column;
}

inline bool liveFill(uint32_t tile, uint16_t attr) {
    return (attr & 31) == 29 && tile >= 0x6b600 && tile <= 0x6b610;
}

inline bool healthStrip(uint32_t tile, uint16_t attr) {
    const unsigned palette = attr & 31;
    return liveFill(tile,attr) || (tile == 0x6b611 && palette == 29) ||
        ((palette == 27 || palette == 28) && tile >= 0x6b620 && tile <= 0x6b63e);
}

inline uint32_t fillColour(unsigned column, unsigned width, bool right) {
    const unsigned ink = alpha_max_yellow_fill(column, width, right);
    const auto expand = [](unsigned value) { return (value << 3) | (value >> 2); };
    return expand(ink & 31) | (expand((ink >> 5) & 31) << 8) | (expand((ink >> 10) & 31) << 16);
}

} // namespace alpha::hyper_max_hud
