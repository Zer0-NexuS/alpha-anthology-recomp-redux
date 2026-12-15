// Private proof that every layer sharing a stage identity reaches the GPU.
extern "C" {
#include "background_travel.h"
}
#include "../src/widescreen_travel.h"
#include "../third_party/cps2recomp/fight/wide_ends.h"
#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <set>
int main(){
 auto s=std::make_unique<saturn>();std::memset(s.get(),0,sizeof(*s));
 s->wram_h[0x5da79]=2;s->wram_h[0x5da7d]=3;
 std::set<unsigned> codes;for(const auto& a:alpha_saturn_background_profiles)codes.insert(a.code);
 unsigned checked=0,multiple=0,endpointChecks=0;
 for(unsigned code:codes){
  std::array<uint32_t,800> p;p.fill(0xffffffffu);alpha_saturn_background_profile_params(code,p.data());unsigned count=0;
  for(const auto& a:alpha_saturn_background_profiles)if(a.code==code){
   if(p[794+(a.layer-1)*2]!=(a.left|(a.right<<16))||p[795+(a.layer-1)*2]!=(a.lo|(a.hi<<16)))return 1;
   int prior=-1;
   for(int x=a.lo*256;x<=int(a.hi*256);++x){int left=alpha_wide_background_x(x,-80,80,512,a.left,a.right,a.lo,a.hi);if(prior>=0&&(left<prior||left-prior>1))return 2;prior=left;}
   for(int sourceWidth:{320,352})for(int cameraSpan:{208,384,672}){
    auto fitted=p;
    alpha_saturn_fit_wide_background(&a,sourceWidth,cameraSpan,fitted.data()+794+(a.layer-1)*2);
    const int side=(512-sourceWidth)/2;
    const int measuredTravel=a.hi-a.lo,measuredSpan=cameraSpan-2*int(a.camera_inset);
    const int oldInset=measuredTravel*int(a.camera_inset)/measuredSpan;
    const int inset=measuredTravel*side/measuredSpan;
    const int first=a.lo+inset-oldInset,last=a.hi-inset+oldInset;
    const auto art=fitted[794+(a.layer-1)*2];
    if(fitted[795+(a.layer-1)*2]!=unsigned(first|(last<<16)))return 6;
    const int fitLeft=art&65535,fitRight=art>>16;
    auto originalLeft=[&](int scroll,int camera){
     return scroll-side-cps2recomp::wide::FarScroll(measuredTravel,measuredSpan,camera,0,cameraSpan,side,cameraSpan-side,side,{});
    };
    if(fitRight-fitLeft>=512){
     const int atFirst=alpha_wide_background_x(first*256,-side,side,512,fitLeft,fitRight,first,last);
     const int atLast=alpha_wide_background_x(last*256,-side,side,512,fitLeft,fitRight,first,last);
     const int expectedFirst=alpha_wide_clamp(originalLeft(first,side),fitLeft,fitRight-512)*256;
     const int expectedLast=alpha_wide_clamp(originalLeft(last,cameraSpan-side),fitLeft,fitRight-512)*256;
     // The CPS2 helper truncates relative scroll before fitting it.
     if(std::abs(atFirst-expectedFirst)>256||std::abs(atLast-expectedLast)>256){
      std::fprintf(stderr,"Stage %08x layer %u width %d camera span %d: got %d,%d expected %d,%d\n",
                   a.code,a.layer,sourceWidth,cameraSpan,atFirst,atLast,expectedFirst,expectedLast);
      return 7;
     }
     endpointChecks+=2;
    }else{
     const int center=alpha_wide_background_x(first*256,256-side,side,512,fitLeft,fitRight,first,last);
     if(std::abs(2*(center/256)-fitLeft-fitRight)>1)return 8;
     ++endpointChecks;
    }
   }
   ++count;++checked;
  }
  multiple+=count>1;
 }
 std::ifstream in("cache/saturn/zero3/STG00.Z",std::ios::binary);in.read(reinterpret_cast<char*>(s->wram_h+0xb0000),64);if(!in)return 3;
 std::array<uint32_t,800> p{};alpha_saturn_background_travel_params(s.get(),512,p.data());
 if(p[790]||p[792]||p[794]||p[796]||p[798])return 4;
 const uint8_t cameraPointer[]={0x26,0x05,0x40,0x00};
 std::memcpy(s->wram_h+0x51854,cameraPointer,sizeof(cameraPointer));
 s->wram_h[0x54044]=0xff;s->wram_h[0x54045]=0x80; // -128
 s->wram_h[0x54046]=0x01;s->wram_h[0x54047]=0x80; // 384
 if(alpha_saturn_original_camera_span(s.get())!=512)return 9;
 p[786]=352;
 alpha_saturn_background_travel_params(s.get(),512,p.data());
 if(const auto* view=alpha_saturn_retail_stage(s.get(),512);view){
  int left,right;alpha_saturn_retail_camera(s.get(),512,352,256,640,&left,&right);
  if(left!=view->first||right!=view->last)return 10;
 }else return 10;
 std::ifstream sagat("cache/saturn/zero3/STG0B.Z",std::ios::binary);
 sagat.read(reinterpret_cast<char*>(s->wram_h+0xb0000),64);if(!sagat)return 11;
 alpha_saturn_background_travel_params(s.get(),512,p.data());
 if(p[793]!=2||p[794]||p[796]!=(32u|(480u<<16)))return 12;
 alpha_saturn_background_stage_params(0x1bfdea7bu,p.data());
 if(p[793]!=5||p[796]!=(16u|(496u<<16)))return 13;
 alpha_saturn_background_stage_params(0x1f1cc7cbu,p.data());
 if(p[793]!=7||p[796]!=(48u|(52u<<16)))return 14;
 alpha_saturn_background_travel_params(s.get(),384,p.data());for(unsigned i=793;i<800;++i)if(p[i])return 5;
 std::printf("{\"passed\":true,\"stage_identities\":%zu,\"layer_profiles_checked\":%u,\"multiple_layer_stages\":%u,\"cps2_camera_endpoint_checks\":%u,\"ryu_retail_limits_applied\":true,\"native_4_3_clears_all_profiles\":true}\n",codes.size(),checked,multiple,endpointChecks);
}
