#pragma once
#include "../third_party/cps2recomp/fight/wide_ends.h"
#include "widescreen_projection.h"
namespace alpha::stage_view {
inline constexpr cps2recomp::wide::Ends alphaEnds[]={{7,7},{0,0},{7,7},{0,0},{7,7},{30,30},{0,0},{7,7},{36,36},{36,36},{0,0},{30,30},{30,30}};
struct AlphaView {int actors=0,background=0,far=0;};
inline AlphaView alphaView(int stage,int camera,int lo,int hi){
 if(stage<0||stage>=13||hi<lo+128)return{};
 const auto ends=alphaEnds[stage];const int progress=camera-lo,from=64+ends.left,to=hi-lo-64-ends.right;
 AlphaView view;view.actors=cps2recomp::wide::ViewShift(camera,lo,hi,64,ends);view.background=view.actors;
 if((stage==8||stage==9)&&to>from){
  // The original ruins' near arch and distant bitmap jointly cover the
  // full512 columns from native background progress162 onward. At the
  // original Gold left stop100, a translation of the far bitmap alone
  // cannot cover both sides of its opening. Fit the WHOLE background pan
  //100..284 to162..284, keeping actors and their movement space unchanged.
  // The native near row-scroll table is constant192: its rate is1, while
  // the far map's rate is1/2. Both use this same effective background camera.
  view.background=alpha_wide_fit_projected_shift(view.actors,progress,64,1,1,from,to,162,to+512,512);
 }
 view.far=alpha_wide_projected_shift(view.background,progress,64,1,2);
 if(stage==2||stage==4){
  // Each title retains its own graphics. Alpha's original Great Wall far
  // map has the same measured672-pixel painted span, at phase origin288.
  view.far=alpha_wide_fit_projected_shift(view.background,progress,64,1,2,from,to,0,672,512);
 }
 return view;
}
}
