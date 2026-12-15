#pragma once
#include <algorithm>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

namespace alpha {
enum class VideoFilter : unsigned {Nearest,Normal2x,Bilinear,Sharp,CRT};
inline constexpr const char *videoFilterNames[]={"NEAREST","NORMAL 2X","BILINEAR","SHARP BILINEAR","CRT"};
// Returns the texture multiplier. Presentation geometry always uses the
// unfiltered source dimensions, including the original integer-pixel grid.
inline unsigned FilterPixels(std::span<const uint32_t> src,unsigned w,unsigned h,VideoFilter filter,std::vector<uint32_t> &out){
    if(!w||!h||src.size()!=size_t(w)*h||unsigned(filter)>4)throw std::invalid_argument("Invalid filter input");
    if(filter!=VideoFilter::Normal2x&&filter!=VideoFilter::Sharp)return 1;
    out.resize(size_t(w)*h*4);
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
        auto e=src[y*w+x];uint32_t q0=e,q1=e,q2=e,q3=e;
        const size_t at=size_t(y*2)*(w*2)+x*2;out[at]=q0;out[at+1]=q1;out[at+w*2]=q2;out[at+w*2+1]=q3;
    }
    return 2;
}
inline std::vector<uint32_t> CRTMask(unsigned sourceHeight,unsigned strength){
    if(!sourceHeight||sourceHeight>4096||strength>100)throw std::invalid_argument("Invalid CRT mask");
    std::vector<uint32_t> pixels(sourceHeight*4);
    for(unsigned n=0;n<pixels.size();++n)pixels[n]=n%4>=2?(strength*255/100)<<24:0;
    return pixels;
}
}
