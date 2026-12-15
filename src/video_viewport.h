#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>

namespace alpha {
enum class DisplayMode { Wide, Authentic, IntegerPixels };
struct Viewport {double x=0,y=0,width=0,height=0;};
inline Viewport VideoViewport(int outputWidth,int outputHeight,int sourceWidth,int sourceHeight,DisplayMode mode){
    if(outputWidth<=0||outputHeight<=0||sourceWidth<=0||sourceHeight<=0)return {};
    double width,height;
    if(mode==DisplayMode::IntegerPixels){
        double scale=std::floor(std::min(double(outputWidth)/sourceWidth,double(outputHeight)/sourceHeight));
        if(scale<1)scale=std::min(double(outputWidth)/sourceWidth,double(outputHeight)/sourceHeight);
        width=sourceWidth*scale;height=sourceHeight*scale;
    }else{
        const double aspect=mode==DisplayMode::Authentic?4.0/3:16.0/9;
        width=std::min(double(outputWidth),outputHeight*aspect);height=width/aspect;
    }
    return {(outputWidth-width)/2,(outputHeight-height)/2,width,height};
}
inline bool ExpandFlatBackdrop(std::span<uint32_t> pixels,int width,int height,int left,int top,int sourceWidth,int sourceHeight){
    if(width<=0||height<=0||pixels.size()!=size_t(width)*height||left<0||top<0||sourceWidth<=0||sourceHeight<=0||left+sourceWidth>width||top+sourceHeight>height)return false;
    const auto color=pixels[top*width+left];
    for(int x=left;x<left+sourceWidth;++x)if(pixels[top*width+x]!=color||pixels[(top+sourceHeight-1)*width+x]!=color)return false;
    for(int y=top;y<top+sourceHeight;++y)if(pixels[y*width+left]!=color||pixels[y*width+left+sourceWidth-1]!=color)return false;
    std::fill_n(pixels.begin(),top*width,color);std::fill(pixels.begin()+(top+sourceHeight)*width,pixels.end(),color);
    for(int y=top;y<top+sourceHeight;++y){std::fill_n(pixels.begin()+y*width,left,color);std::fill(pixels.begin()+y*width+left+sourceWidth,pixels.begin()+(y+1)*width,color);}
    return true;
}
}
