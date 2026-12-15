/* Native wide camera limits must fit the full view in the retail stage. */
#include "../src/max/native_stage_view.h"
#include "../cache/max/native_layout/stage_sprite_follow.h"
#include <stdio.h>
#include <stdlib.h>
static unsigned checks,cases;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"Background fit failed line%d\n",__LINE__);exit(1);}}while(0)
int main(void){
 for(int stage=0;stage<42;++stage){
  const int lo=alpha_max_stage_envelopes[stage][1][0],hi=alpha_max_stage_envelopes[stage][1][1];
  int first,last;
  alpha_max_stage_camera_bounds(stage,256,640,&first,&last);
  CHECK(first>=320&&last<=576&&first<=last);
  int previous=-10000;
  for(int camera=256;camera<=640;++camera){
   const int shift=alpha_max_stage_background_shift(stage,camera,256,640),shown=camera-shift;
   if(hi-lo>=512){
    CHECK(shown-64>=lo);CHECK(shown+448<=hi);
   }
   CHECK(shown>=first&&shown<=last);
   if(camera>=first&&camera<=last)CHECK(shift==0);
   if(camera>256){CHECK(shown>=previous);CHECK(shown-previous<=1);}
   previous=shown;++cases;
  }
 }
 CHECK(alpha_max_stage_background_shift(0,256,640,640)==0);
 CHECK(alpha_max_stage_background_shift(0,256,640,256)==0);
 CHECK(alpha_max_stage_background_shift(0,256,256,640)==-98);
 CHECK(alpha_max_stage_background_shift(0,640,256,640)==99);
 const int repaired_stops[][3] = {{1,353,494},{2,370,438},{5,384,576},{11,405,490},
  {13,331,500},{15,367,528},{22,384,576},{23,370,438},{36,370,438},{41,331,485}};
 for(unsigned n=0;n<sizeof(repaired_stops)/sizeof(repaired_stops[0]);++n){
  int first,last;
  alpha_max_stage_camera_bounds(repaired_stops[n][0],256,640,&first,&last);
  CHECK(first==repaired_stops[n][1]&&last==repaired_stops[n][2]);
 }
 /* Policies recovered from the original scene routines, including the
    unanchored half-rate Ryu panorama that overwrote the old right edge. */
 CHECK(alpha_max_stage_follow_rate(2,0,0,0)==8);
 CHECK(alpha_max_stage_follow_rate(2,2,0,0)==0);
 CHECK(alpha_max_stage_follow_rate(3,0,1,0)==15);
 CHECK(alpha_max_stage_follow_rate(3,2,0,15)==0);
 CHECK(alpha_max_stage_follow_rate(37,0,0,0x86)==6);
 CHECK(alpha_max_stage_follow_rate(37,2,0,0x86)==0);
 for(int rate=-16;rate<=32;++rate)for(int fraction=0;fraction<65536;fraction+=32768)
  for(int camera=256;camera<=640;++camera){
   int shift=alpha_max_stage_background_shift(0,camera,256,640);
   int64_t original=(int64_t)-16*65536-(int64_t)rate*(camera-448)*4096+fraction;
   int64_t projected=(int64_t)-16*65536-(int64_t)rate*(camera-shift-448)*4096+fraction;
   CHECK(alpha_max_fixed_floor(original)+alpha_max_position_shift(original,rate,shift)==alpha_max_fixed_floor(projected));
  }
 printf("{\"passed\":true,\"checks\":%u,\"camera_cases\":%u,\"original_stage_profiles\":42,\"full_view_width\":512}\n",checks,cases);
}
