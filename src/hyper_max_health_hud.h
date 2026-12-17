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

inline bool fighterArt(uint32_t tile) {
    // The pinned base/legacy fighter atlas ends below 68000. The four MAX
    // actors occupy A8000..BBDFF; their shared portraits start at BBE00.
    // Neither an actor's palette nor its airborne screen position makes it HUD.
    return tile < 0x68000u || (tile >= 0xa8000u && tile < 0xbbe00u);
}

inline bool fighterObject(uint32_t tile, uint16_t attr) {
    // The base atlas also supplies ROUND/KO mattes in palette 30. Preserve
    // their original panel placement; only fighter palettes use it as art.
    const unsigned palette = attr & 31u;
    return (tile < 0x68000u && (palette < 0x15u || palette == 0x16u)) ||
        (tile >= 0xa8000u && tile < 0xbbe00u);
}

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

inline bool nameGlyph(uint32_t tile,uint16_t attr) {
    if((attr&31)!=22)return false;
    // The pinned roster emits four cells per name. Round pips use 69020
    // in the same palette and retain their centered coordinates.
    return (tile>=0x6b6f4&&tile<=0x6b6fb)||(tile>=0x6b718&&tile<=0x6b71f)||
        (tile>=0x6b734&&tile<=0x6b73f)||(tile>=0x6b754&&tile<=0x6b75f)||
        (tile>=0x6b774&&tile<=0x6b77f)||(tile>=0x6b7d4&&tile<=0x6b7df)||
        (tile>=0x6b7e4&&tile<=0x6b80b)||(tile>=0x6b898&&tile<=0x6b89f)||
        (tile>=0x6c420&&tile<=0x6c433)||(tile>=0xbc6cf&&tile<=0xbc6de);
}

inline uint32_t fillColour(unsigned column, unsigned width, bool right) {
    const unsigned ink = alpha_max_yellow_fill(column, width, right);
    const auto expand = [](unsigned value) { return (value << 3) | (value >> 2); };
    return expand(ink & 31) | (expand((ink >> 5) & 31) << 8) | (expand((ink >> 10) & 31) << 16);
}

} // namespace alpha::hyper_max_hud
