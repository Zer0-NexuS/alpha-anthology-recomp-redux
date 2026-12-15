#pragma once
#include <string>
#include <string_view>
#include <array>
#include "video_filters.h"

namespace alpha {
struct PresentationOptions {
    bool original=false,muted=false,mono=false,fullscreen=false;
    unsigned volume=100;
    std::array<bool,2> vibration{true,true};
    bool integerPixels=false;
    VideoFilter filter=VideoFilter::Normal2x;
    unsigned scanlines=35;
    bool vsync=true;
    unsigned windowWidth=1920,windowHeight=1080;
    bool bezel=true;
    std::string encode() const;
    static PresentationOptions decode(std::string_view);
    bool operator==(const PresentationOptions &) const=default;
};
}
