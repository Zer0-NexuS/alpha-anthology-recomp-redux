#pragma once
#include <cstdint>
namespace rhk {
using FilterFlags=std::uint32_t;
inline constexpr FilterFlags filter_normal2x=1,filter_crt=2,filter_sharp=4,filter_bilinear=8,filter_all=15;
inline constexpr FilterFlags legacy_filter_flags(int value){
 return value<=0?filter_normal2x:value==1?(filter_normal2x|filter_crt):value==2?filter_sharp:value==3?filter_bilinear:0;
}
}
