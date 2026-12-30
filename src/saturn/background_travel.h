#pragma once
#include "retail_stage_view.h"
#include "background_profiles.h"
#include "viewport.h"
/* Recover the original travel from the recorded wide camera limits, then
 * fit the layer over the current playable range following CPS2 FarScroll. */
static inline void alpha_saturn_fit_wide_background(const alpha_saturn_background_profile *a,
                                                    unsigned source_width,int camera_span,uint32_t *slots){
 if(source_width!=320u&&source_width!=352u)return;
 const int side=(512-(int)source_width)/2;
 const int measured_span=camera_span-2*(int)a->camera_inset;
 if(camera_span<=2*side||measured_span<=0)return;
 const int measured_travel=(int)a->hi-(int)a->lo;
 const int measured_inset=measured_travel*(int)a->camera_inset/measured_span;
 const int native_inset=measured_travel*side/measured_span;
 const int correction=native_inset-measured_inset;
 const int trim=native_inset>side?native_inset-side:0;
 const int first=(int)a->lo-measured_inset+trim,last=(int)a->hi+measured_inset+(int)source_width-trim;
 const unsigned left=first>(int)a->left?(unsigned)first:a->left;
 const unsigned right=last<(int)a->right?(unsigned)last:a->right;
 slots[0]=left|(right<<16);
 slots[1]=(uint32_t)((int)a->lo+correction)|((uint32_t)((int)a->hi-correction)<<16);
}
static inline void alpha_saturn_background_profile_params_for_view(uint32_t code,unsigned source_width,int camera_span,uint32_t *p){
 for(unsigned i=794;i<800;++i)p[i]=0;
 for(unsigned i=0;i<sizeof(alpha_saturn_background_profiles)/sizeof(alpha_saturn_background_profiles[0]);++i){
  const alpha_saturn_background_profile *a=&alpha_saturn_background_profiles[i];
  if(a->code!=code)continue;
  uint32_t *slots=p+794+(a->layer-1)*2;
  slots[0]=a->left|(a->right<<16);
  slots[1]=a->lo|(a->hi<<16);
  // Keep these diagnostic measurements in their original coordinate space.
  if(a->layer!=2||(code!=0xe0cbcf19u&&code!=0x1f1cc7cbu))
   alpha_saturn_fit_wide_background(a,source_width,camera_span,slots);
 }
}
static inline void alpha_saturn_background_profile_params(uint32_t code,uint32_t *p){
 alpha_saturn_background_profile_params_for_view(code,0,0,p);
}
static inline void alpha_saturn_background_stage_params(uint32_t code,uint32_t *p){
 p[790]=0;
 p[792]=0;
 p[793]=0;
 for(unsigned i=794;i<800;++i)p[i]=0;
 if(code==0xe0cbcf19u){
  // The two visible sections of Sagat's original sky meet behind the statue.
  p[793]=2;
  p[796]=32u|(480u<<16);
  p[797]=62u|(97u<<16);
 }else if(code==0x543fd016u){
  // The original NBG0 floor keeps its full 352-dot terrain envelope.
  // NBG1's finite ceiling and NBG2's distant lava have separate travel.
  p[793]=10;
  p[794]=348u|(352u<<16);p[795]=419u|(508u<<16);
  p[796]=32u|(36u<<16);p[797]=57u|(102u<<16);
 }else if(code==0xd9b3d3d2u){
  // Register the house and distant canopy in native texels, independently
  // of the foreground trees and their full camera travel.
  p[793]=4;
  p[794]=400u|(404u<<16);p[795]=409u|(517u<<16);
  p[796]=400u|(404u<<16);p[797]=437u|(490u<<16);
 }else if(code==0x51e035a2u){
  // T. Hawk's original cloud strip has four texels of safe travel once
  // proportionally framed for 512 columns. The arena uses its own limits.
  p[793]=6;
  p[794]=286u|(290u<<16);
  p[795]=302u|(369u<<16);
 }else if(code==0x1f1cc7cbu){
  // Dhalsim's far temple and sky occupy NBG2. Its authored 432 columns
  // leave four texels of travel after fitting a 428-texel view. The floor
  // continues to follow the main camera.
  p[793]=7;
  p[794]=325u|(955u<<16);
  p[795]=392u|(536u<<16);
  p[796]=48u|(52u<<16);
  p[797]=75u|(100u<<16);
 }else if(code==0x6dbcc99eu){
  // Vega's far plane has 512 painted columns. Reserve four for parallax.
  p[793]=8;
  p[794]=256u|(260u<<16);
  p[795]=293u|(378u<<16);
 }else if(code==0x62b7537du){
  // NBG3's retail skyline sits behind a terrain aperture. Keep its origin
  // registered to the aperture and limit the relative parallax to +/-2.
  p[793]=9;
  p[798]=432u;
  p[799]=2u;
 }else if(code==0x1bfdea7bu){
  // NBG2's painted sky supplies the palette for the outer transparent gaps.
  p[793]=5;
  p[796]=16u|(496u<<16);
 }
}

static inline void alpha_saturn_background_travel_params(const saturn *s,unsigned width,uint32_t *p){
 const uint32_t code=alpha_saturn_battle_scene(s,width)?alpha_saturn_stage_fingerprint(s):0;
 alpha_saturn_background_stage_params(code,p);
}
