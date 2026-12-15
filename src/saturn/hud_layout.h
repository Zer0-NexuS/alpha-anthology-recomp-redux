#pragma once
#include "vulkan_renderer.h"
#include "../power_meter_fill.h"
/* Roles originate in the verified retail descriptor renderer, never screen
 * position or an atlas-address guess. Zero keeps the original primitive. */
enum {
 ALPHA_HUD_NONE,ALPHA_HUD_PORTRAIT_LEFT,ALPHA_HUD_PORTRAIT_RIGHT,
 ALPHA_HUD_NAME_LEFT,ALPHA_HUD_NAME_RIGHT,ALPHA_HUD_LIFE_LEFT,
 ALPHA_HUD_LIFE_RIGHT,ALPHA_HUD_BACK_LEFT,ALPHA_HUD_BACK_RIGHT,ALPHA_HUD_FRAME,
 ALPHA_HUD_SUPER_LEFT,ALPHA_HUD_SUPER_RIGHT
};
enum { ALPHA_HUD_SHADED_FILL = 1u << 25, ALPHA_HUD_MAX_YELLOW_FILL = 1u << 26 };

#define ALPHA_METER_INLINE static inline
#define ALPHA_METER_UINT unsigned
#include "max_yellow_fill.inc"
#undef ALPHA_METER_UINT
#undef ALPHA_METER_INLINE

static inline int alpha_hud_life_role(unsigned role){
 return role==ALPHA_HUD_LIFE_LEFT||role==ALPHA_HUD_LIFE_RIGHT;
}

static inline int alpha_hud_yellow_fill_material(const saturn_vk_vdp1_op *op,unsigned role){
 // The living portion uses pen 0x1d2 on both sides. The rectangles behind
 // it are the damage trace and carry separate, player-specific pens.
 return alpha_hud_life_role(role)&&!op->textured&&op->flat==0x1d2u&&op->pmod==0x08c0u&&
        op->xy[0]==op->xy[2]&&op->xy[4]==op->xy[6]&&op->xy[0]!=op->xy[4]&&
        op->xy[1]==op->xy[7]&&op->xy[3]==op->xy[5]&&op->xy[5]>op->xy[1];
}

static inline int alpha_hud_power_fill_material(const saturn_vk_vdp1_op *op,unsigned role){
 if(role!=ALPHA_HUD_SUPER_LEFT&&role!=ALPHA_HUD_SUPER_RIGHT)return 0;
 const unsigned palette=role==ALPHA_HUD_SUPER_LEFT?0x1b0u:0x1c0u;
 if(op->textured){
  // V-ISM has a tiled fill, including stepped and partially charged cells.
  return op->pmod==0x0880u&&op->colr==palette&&op->tw==16u&&op->th==16u&&
         op->chr>=0x31e00u&&op->chr<=0x34780u&&op->xy[1]==204;
 }
 // A-ISM's three steps and X-ISM's single fill are flat paletted quads.
 return op->pmod==0x08c0u&&(op->flat==palette+9u||op->flat==palette+11u||op->flat==palette+13u);
}
static inline int alpha_hud_power_meter_offset(unsigned width,int max_layout){
 // PSP MAX shifts the complete assembly by the width of the added wing.
 return ((int)width-384)/2+(max_layout?0:8);
}
static inline int alpha_hud_geometry_at_layout(unsigned role,saturn_vk_vdp1_op *op,
                                                unsigned width,int max_meter){
 if(!role)return 0;
 if(op->kind!=SATURN_VK_VDP1_QUAD)return -1;
 if(role==ALPHA_HUD_SUPER_LEFT||role==ALPHA_HUD_SUPER_RIGHT){
  // The original 384-wide canvas has an eight-pixel outer frame inset.
  // Apply placement to the host-owned packet, independent of CPU caches.
  int offset=alpha_hud_power_meter_offset(width,max_meter);
  int delta=role==ALPHA_HUD_SUPER_LEFT?-offset:offset;
  for(unsigned n=0;n<8;n+=2)op->xy[n]+=delta;
  return 1;
 }
 if(role==ALPHA_HUD_PORTRAIT_LEFT||role==ALPHA_HUD_NAME_LEFT||
    role==ALPHA_HUD_PORTRAIT_RIGHT||role==ALPHA_HUD_NAME_RIGHT){
  int delta=(role==ALPHA_HUD_PORTRAIT_LEFT||role==ALPHA_HUD_NAME_LEFT)?-80:80;
  for(unsigned n=0;n<8;n+=2)op->xy[n]+=delta;
  return 1;
 }
 if(alpha_hud_life_role(role)){
  if(width==384)return 0;
  if(op->textured)return -1;
  int anchor=role==ALPHA_HUD_LIFE_LEFT?239:272;
  for(unsigned n=0;n<8;n+=2){
   int distance=role==ALPHA_HUD_LIFE_LEFT?anchor-op->xy[n]:op->xy[n]-anchor;
   if(distance<0||distance>125)return -1;
   int extended=(distance*205+62)/125;
   op->xy[n]=anchor+(role==ALPHA_HUD_LIFE_LEFT?-extended:extended);
  }
  return 1;
 }
 return role>=ALPHA_HUD_BACK_LEFT&&role<=ALPHA_HUD_FRAME?2:-1;
}
static inline int alpha_hud_geometry_at_width(unsigned role,saturn_vk_vdp1_op *op,unsigned width){
 return alpha_hud_geometry_at_layout(role,op,width,0);
}
static inline int alpha_hud_geometry(unsigned role,saturn_vk_vdp1_op *op){return alpha_hud_geometry_at_width(role,op,512);}
