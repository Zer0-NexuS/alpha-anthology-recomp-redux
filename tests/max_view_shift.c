#include "../src/max/native_view_shift.h"
#include <stdio.h>
#include <stdlib.h>
static unsigned checks;
#define CHECK(v) do{++checks;if(!(v)){fprintf(stderr,"View shift failure %d: %s\n",__LINE__,#v);exit(1);}}while(0)
int main(void){
 for(int camera=256;camera<=640;++camera){
  int shift=alpha_max_view_shift(camera,256,640,64);
  CHECK(shift>=-64&&shift<=64);
  CHECK(camera-shift-64>=256);CHECK(camera-shift+448<=1024);
  /* The fitted camera has one rate over its complete path. Previously the
     correction started only in the last 64 pixels at either end. */
  CHECK(abs((camera-shift-320)*3-(camera-256)*2)<=1);
  if(camera>256){int previous=camera-1-alpha_max_view_shift(camera-1,256,640,64);
   CHECK(camera-shift>=previous&&camera-shift-previous<=1);}
  /* Original world/collision coordinate is an input, never changed. At a
     corner the original 4:3 picture lies against that side of the wide view. */
  if(camera==256)CHECK(64+(280-camera)+shift==24);
  if(camera==640)CHECK(64+(1000-camera)+shift==488);
  for(int quarter=-160;quarter<=160;++quarter){
   float original=(float)quarter*.25f;
   float adjusted=alpha_max_view_offset(original,shift);
   CHECK((int)(adjusted+.5f)==(int)(original+.5f)+shift);
  }
 }
 CHECK(alpha_max_view_shift(255,256,640,64)==0);CHECK(alpha_max_view_shift(641,256,640,64)==0);
 CHECK(alpha_max_view_shift(10,0,100,64)==0);
 CHECK(alpha_max_layer_rate(12,1,14)==16);
 CHECK(alpha_max_layer_rate(0x1c,0,8)==16);
 CHECK(alpha_max_layer_rate(4,2,4)==16);
 /* Slow parallax must retain its direction and native ratio as the camera
    enters and leaves both ends. Include half-pixel drift and negative maps. */
 for(int rate=0;rate<=32;++rate)for(int fraction=0;fraction<65536;fraction+=32768){
  int previous=0;
  for(int camera=256;camera<=640;++camera){
   int64_t raw=(int64_t)rate*(camera-448)*4096+fraction;
   int shift=alpha_max_view_shift(camera,256,640,64);
   int original=(int)alpha_max_fixed_floor(raw);
   int shown=original-alpha_max_scroll_shift(raw,rate,shift);
   CHECK(shown==(int)alpha_max_fixed_floor((int64_t)rate*(camera-shift-448)*4096+fraction));
   if(camera>256){CHECK(shown>=previous);CHECK(shown-previous<=(rate+15)/16);}
   previous=shown;
  }
 }
 printf("{\"passed\":true,\"checks\":%u,\"camera_limits_unchanged\":[256,640],\"render_camera_range\":[320,576],\"corner_rate_changes\":false,\"parallax_rates_checked\":33,\"fractional_drift_phases_checked\":2,\"world_coordinates_modified\":false}\n",checks);
 return 0;
}
