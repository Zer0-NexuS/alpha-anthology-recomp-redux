#pragma once
#include "../video_filters.h"
namespace alpha::gpu {
// Contract with the unchanged shared presentation.hlsl kernel.
inline constexpr unsigned presentationFlags(VideoFilter filter)noexcept{
    switch(filter){
        case VideoFilter::Nearest:return 0;
        case VideoFilter::Normal2x:return 1;
        case VideoFilter::CRT:return 2;
        case VideoFilter::Sharp:return 4;
        case VideoFilter::Bilinear:return 8;
    }return 0;
}
}
