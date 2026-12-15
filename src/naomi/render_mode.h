#pragma once
#include <string_view>
namespace alpha::naomi {
enum class RenderMode { Original, Full224 };
inline constexpr const char* renderModeLabel(RenderMode mode){return mode==RenderMode::Full224?"384x224 4:3 FULL":"Original";}
// These Zero 3 ports place the224-line logical picture at y8..456,
// doubled vertically, with384 columns distributed over640 host coordinates.
// The surrounding8+24 lines are blank video padding, not game artwork.
inline constexpr unsigned fullWidth=384,fullHeight=224,originalWidth=640,originalHeight=480;
inline constexpr float pictureTop=8.f,pictureHeight=448.f;
}
