#pragma once
#include "../video_viewport.h"
#include <array>
#include <span>
#include <stdexcept>

namespace alpha::native_options {

inline std::array<uint8_t,6> originalDisplayFields(std::span<const uint8_t> image){
    if(image.size()<6)throw std::runtime_error("Original native display image is incomplete");
    const auto signedByte=[](uint8_t n){return n<128?int(n):int(n)-256;};
    if(std::abs(signedByte(image[0]))>16||std::abs(signedByte(image[1]))>16
       ||image[2]>16||image[3]>1||image[4]<90||image[4]>100||image[5]<90||image[5]>100)
        throw std::runtime_error("Original native display setting is invalid");
    return {image[0],image[1],image[2],image[3],image[4],image[5]};
}

struct OriginalDisplayProjection {
    // Original SLUS149BA0 registers in address order:00,20,70,80,90,A0,D0.
    std::array<uint64_t,7> registers{};
    unsigned sceneWidth=640,sceneHeight=448,sceneLeft=0,sceneTop=0;
    double offsetX=0,offsetY=0,secondCircuitY=0;
    unsigned firstCircuitAlpha=128;
    bool linear=false;
    bool integerPixels=false;
    Viewport scene(Viewport rectangle)const{
        // The PC integer mode owns its exact pixel grid. Keep the native
        // ratio preference for authentic/wide modes without resampling it.
        if(integerPixels)return rectangle;
        rectangle.x+=rectangle.width*sceneLeft/640;
        rectangle.y+=rectangle.height*sceneTop/448;
        rectangle.width*=double(sceneWidth)/640;
        rectangle.height*=double(sceneHeight)/448;
        return rectangle;
    }
};

// Execute fixed, statically compiled original display math. No instruction
// fetch/decoder and no PS2 GPU model. The output is adapted to native GPU draws.
OriginalDisplayProjection originalDisplayProjection(std::span<const uint8_t> image);

}
