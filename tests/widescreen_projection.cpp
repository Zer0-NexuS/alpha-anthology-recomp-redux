#include "../src/widescreen_travel.h"
#include "../src/widescreen_projection.h"
#include <cstdio>
#include <initializer_list>
int main(){int checked=0;
 for(int span:{128,129,192,255,384,640})for(int numerator:{1,2,3})for(int denominator:{1,2,4}){
  int priorMain=-1,priorPlane=-1;
  for(int d=0;d<=span;++d){
   const int shift=alpha_wide_view_shift(256+d,256,256+span,64),view=d-shift-64;
   const int move=alpha_wide_projected_shift(shift,d,64,numerator,denominator);
   const int plane=d*numerator/denominator-64-move;
   if(view<0||view>span-128||plane!=view*numerator/denominator||view<priorMain||plane<priorPlane)return 1;
   if(d==0&&(view||plane))return 2;
   if(d==span&&(view!=span-128||plane!=(span-128)*numerator/denominator))return 3;
   priorMain=view;priorPlane=plane;++checked;
  }
 }
 int finite=0,previous=-1;
 for(int progress=71;progress<=313;++progress){
  int shift=alpha_wide_fit_projected_shift(0,progress,64,1,2,71,313,0,672,512);
  int first=progress/2-shift,wanted=64+(progress-64)/2;
  if(first<67||first>160||first<previous||first+512>672)return 4;
  // Uniform travel in the original integer phase, not a corner clamp.
  const int numerator=(wanted-67)*93;
  if((first-67)*121>numerator||numerator>=(first-66)*121)return 5;
  if(progress==71&&first!=67)return 6;
  if(progress==313&&first!=160)return 7;
  if(alpha_wide_fit_projected_shift(0,progress,64,1,2,71,313,-2048,4096,512)!=
     alpha_wide_projected_shift(0,progress,64,1,2))return 8;
  previous=first;++finite;
 }
 std::printf("WIDESCREEN_PROJECTION passed=1 integer_phase_and_monotonic_cases=%d finite_native_plane_cases=%d\n",checked,finite);
}
