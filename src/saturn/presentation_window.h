#pragma once
#include <algorithm>
#include <bit>
#include <cstdint>
#include <stdexcept>
namespace alpha::saturn {
struct PresentationWindow {unsigned x,y,width,height;};
inline PresentationWindow presentationWindow(unsigned canvasWidth,unsigned canvasHeight,bool intro,unsigned sourceX,unsigned sourceY,unsigned sourceWidth,unsigned sourceHeight){
 if(!intro)return {0,0,canvasWidth,canvasHeight};
 // The hardware can briefly output 240/256 rows into our 224-row canvas.
 // Origins carry signed coordinates in the uint32 GPU parameter buffer.
 // Use the visible intersection, just as the native render target does;
 // unsigned containment checks incorrectly reject valid negative overscan.
 if(!canvasWidth||!canvasHeight||!sourceWidth||!sourceHeight||sourceWidth>512||sourceHeight>256)throw std::runtime_error("Invalid intro source window");
 const auto x=std::int64_t(std::bit_cast<std::int32_t>(std::uint32_t(sourceX))),y=std::int64_t(std::bit_cast<std::int32_t>(std::uint32_t(sourceY)));
 const auto left=std::max<std::int64_t>(0,x),top=std::max<std::int64_t>(0,y);
 const auto right=std::min<std::int64_t>(canvasWidth,x+sourceWidth),bottom=std::min<std::int64_t>(canvasHeight,y+sourceHeight);
 if(right<=left||bottom<=top)throw std::runtime_error("Invalid intro source window");
 // Retain the complete authored intro. The desktop centres this source in
 // a 4:3 viewport even when the selected game format is widescreen.
 return {unsigned(left),unsigned(top),unsigned(right-left),unsigned(bottom-top)};
}
inline std::uint32_t packedOrigin(PresentationWindow w){return w.x|(w.y<<16);}
inline std::uint32_t packedSize(PresentationWindow w){return w.width|(w.height<<16);}
}
