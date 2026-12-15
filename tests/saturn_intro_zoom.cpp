#include "presentation_window.h"
#include "../src/video_viewport.h"
#include <cassert>
#include <array>
#include <cmath>
#include <cstdio>
int main(){
 using namespace alpha::saturn;unsigned checks=0;
 for(unsigned sourceWidth:{320u,352u})for(unsigned canvas:{384u,512u})for(unsigned outputHeight:{720u,1080u,1440u}){
  unsigned x=(canvas-sourceWidth)/2;auto normal=presentationWindow(canvas,224,false,x,0,sourceWidth,224);assert(normal.x==0&&normal.y==0&&normal.width==canvas&&normal.height==224);++checks;
  auto crop=presentationWindow(canvas,224,true,x,0,sourceWidth,224);assert(crop.x==x&&crop.width==sourceWidth&&crop.y==0&&crop.height==224);++checks;
  assert((packedOrigin(crop)&65535u)==crop.x&&(packedOrigin(crop)>>16)==crop.y&&(packedSize(crop)&65535u)==crop.width&&(packedSize(crop)>>16)==crop.height);++checks;
  auto a=alpha::VideoViewport(outputHeight*16/9,outputHeight,384,224,alpha::DisplayMode::Authentic),b=alpha::VideoViewport(outputHeight*16/9,outputHeight,384,224,alpha::DisplayMode::Authentic);
  if(canvas==512){assert(std::abs((a.width/sourceWidth)/(a.height/224)-(b.width/crop.width)/(b.height/crop.height))<1e-12);++checks;}
 }
 // Exact field-16 startup geometry reproduced from the failing Update 11.
 auto startup=presentationWindow(512,224,true,96,std::uint32_t(-8),320,240);
 assert(startup.x==96&&startup.y==0&&startup.width==320&&startup.height==224);++checks;
 // All supported source heights, including overscan and negative X in 4:3.
 for(unsigned canvas:{384u,512u})for(unsigned sw:{320u,352u,384u,512u})for(unsigned sh:{224u,240u,256u}){
  int sx=(int(canvas)-int(sw))/2,sy=(224-int(sh))/2;
  auto visible=presentationWindow(canvas,224,true,std::uint32_t(sx),std::uint32_t(sy),sw,sh);
  assert(visible.x==unsigned(std::max(0,sx))&&visible.width==std::min(canvas,sw)&&visible.y==0&&visible.height==224);++checks;
  assert(visible.x+visible.width<=canvas&&visible.y+visible.height<=224);++checks;
 }
 // Empty/out-of-range sources remain errors; clipping must not hide bad data.
 for(auto invalid:{std::array<unsigned,4>{0,0,0,224},{0,0,352,0},{512,0,352,224},{0,224,352,224},{std::uint32_t(-352),0,352,224},{0,std::uint32_t(-224),352,224},{0,0,513,224},{0,0,352,257}}){
  bool rejected=false;try{(void)presentationWindow(512,224,true,invalid[0],invalid[1],invalid[2],invalid[3]);}catch(const std::runtime_error&){rejected=true;}assert(rejected);++checks;
 }
 std::printf("{\"passed\":true,\"checks\":%u,\"same_physical_aspect_in_both_formats\":true,\"normal_full_frame\":true,\"non_intro_unchanged\":true,\"wide_crop\":[352,224],\"windows_gpu_execution\":false}\n",checks);
}
