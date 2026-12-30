#pragma once

#include <cstdint>

namespace cps2recomp::native_video {

// RenderLine's panel capture can flag selected palette pens on the winning
// panel object. Use otherwise unused bits of the layer mask and pixel tag.
constexpr unsigned panelPenMask(std::uint16_t mask) { return unsigned(mask) << 16; }
constexpr std::uint32_t kPanelPenPixel = 0x20000000u;

// Select only the Upper battle gauge, including the delayed damage fill.
// This callback is installed on the 512-column battle pass alone.
inline bool upperHealthStrip(std::uint32_t tile,std::uint16_t attr) {
    const unsigned pal=attr&31u;
    return (pal==29 && tile>=0x6c200u && tile<=0x6c211u) ||
           ((pal==27||pal==28) && tile>=0x6c220u && tile<=0x6c23eu);
}

// The 32-column portraits and 32-column timer keep their original size.
// Each 144-column life strip occupies the 208 columns between them.
constexpr int upperHealthBoundary(int x) {
    const bool right=x>192;
    if(right)x=384-x;
    int col=x;
    if(x>=176)col+=64;
    else if(x>32)col+=(x-32)*64/144;
    return right?512-col:col;
}
static_assert(upperHealthBoundary(32)==32 && upperHealthBoundary(176)==240 &&
              upperHealthBoundary(208)==272 && upperHealthBoundary(352)==480);
}
