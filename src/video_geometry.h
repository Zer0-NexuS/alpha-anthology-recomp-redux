#pragma once
namespace alpha {
inline constexpr int sourceWidth=384,sourceHeight=224;
// Original CPS-2 pixels have aspect 7:9. Keep the 224-line stage height:
// (384/224)*(7/9)=4/3 and (512/224)*(7/9)=16/9.
inline constexpr int wideWidth=512,wideHeight=224,wideSide=(wideWidth-sourceWidth)/2;
inline constexpr int sourcePixels=sourceWidth*sourceHeight,widePixels=wideWidth*wideHeight;
}
