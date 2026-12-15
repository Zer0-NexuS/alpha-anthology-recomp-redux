#pragma once

#include <cstdint>

namespace cps2recomp::native_video {

// RenderLine's panel capture can flag selected palette pens on the winning
// panel object. Use otherwise unused bits of the layer mask and pixel tag.
constexpr unsigned panelPenMask(std::uint16_t mask) { return unsigned(mask) << 16; }
constexpr std::uint32_t kPanelPenPixel = 0x20000000u;

}
