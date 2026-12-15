#pragma once
#include "saturn.h"
#include "vulkan_renderer.h"
/* Asset identities come from independently retained original game frames.
 * They select presentation treatment; no guest state or texture is modified. */
enum {ALPHA_SCENE_ORIGINAL=0,ALPHA_SCENE_TITLE=1,ALPHA_SCENE_MODE_MENU=2};
/* The map's scrolling foreground intentionally parks sprites beyond the
 * hardware clip edge. Its background may expose the wider map, but widening
 * that foreground clip also exposes the parked glyphs and ladder pieces. */
static inline int alpha_saturn_map_foreground(const saturn *s,unsigned width){
 return width==512u&&s->wram_h[0x5da75]==1&&s->wram_h[0x5da78]==0&&
  s->wram_h[0x5da79]==2&&s->wram_h[0x5da7d]==1&&s->wram_h[0x5da81]==1;
}
static inline int alpha_saturn_profile_foreground(const saturn *s,unsigned width){
 return width==512u&&s->wram_h[0x5da75]==1&&s->wram_h[0x5da78]==0&&
  s->wram_h[0x5da79]==2&&s->wram_h[0x5da7d]==1&&s->wram_h[0x5da81]==0;
}
static inline void alpha_saturn_route_geometry(saturn_vk_vdp1_op *op,int map,int profile){
 if(op->kind!=SATURN_VK_VDP1_QUAD||!op->textured||op->tw!=16u||op->th!=16u||op->pmod!=0x0880u)return;
 int delta=0;
 if(map){
  // The portrait owns LUT slots 0..3. The opposing ladder uses both
  // the direct palette and the mesh LUT for the same stage entries.
  const unsigned color=op->colr;
  if(color>=0x7000u&&color<=0x7030u&&!(color&15u))delta=-64;
  if(color==0x00a0u||color==0x00b0u||color==0x00c0u||color==0x70a0u||color==0x70d0u)delta=64;
  if(color==0x5110u&&op->chr==0x68180u)op->sys_x1=511;
 }else if(profile&&op->colr==0x7010u){
  // The two vertical profile columns use the same animated tile sequence.
  if(op->xy[0]<=80)delta=-64;
  if(op->xy[0]>=416)delta=64;
 }
 if(!delta)return;
 for(unsigned n=0;n<8;n+=2)op->xy[n]+=delta;
 op->sys_x1=511;
}
static inline unsigned alpha_saturn_map_line_extensions(const saturn_vk_vdp1_op *op,saturn_vk_vdp1_op out[4]){
 if(op->kind!=SATURN_VK_VDP1_QUAD||!op->textured||op->tw!=16u||op->th!=16u||
  op->pmod!=0x0880u||op->colr!=0x5110u||op->chr!=0x68180u)return 0;
 const int x=op->xy[0];
 const int direction=x>=48&&x<64?-16:x>=432&&x<448?16:0;
 if(!direction)return 0;
 for(unsigned i=0;i<4;++i){
  out[i]=*op;
  for(unsigned n=0;n<8;n+=2)out[i].xy[n]+=direction*(int)(i+1);
  out[i].sys_x1=511;
 }
 return 4;
}
static inline int alpha_saturn_title_art(const saturn *s){
 if((s->vdp2_reg[0x20/2]&31u)!=7u||s->vdp2_reg[0x28/2]!=0x0101u||
    s->vdp2_reg[0x44/2]!=0x1e1au||s->vdp2_reg[0x46/2]!=0x201cu)return 0;
 uint64_t hash=UINT64_C(14695981039346656037);
 for(unsigned n=0x1a000u;n<0x22000u;++n)hash=(hash^s->vdp2_vram[n])*UINT64_C(1099511628211);
 return hash==UINT64_C(8545005874962211521);
}
static inline unsigned alpha_saturn_scene_layout(const saturn *s,unsigned width,int intro){
 /* The final logo shot already uses the title's map, before OPENING.Z clears
  * its active byte. Use the selected canvas from that shot's first frame:
  * cropping it to 352 then switching to the canonical 384/512 canvas caused
  * a visible logo-size jump and left the flash/fade confined to pillarboxes. */
 if((width==384u||width==512u)&&alpha_saturn_title_art(s))return ALPHA_SCENE_TITLE;
 if(width!=512u||intro)return ALPHA_SCENE_ORIGINAL;
 if((s->vdp2_reg[0x20/2]&31u)==1u&&s->vdp2_reg[0x28/2]==2u&&
    (s->vdp2_reg[0x3c/2]&7u)==2u&&s->vdp2_reg[0x70/2]==16u&&
    s->vdp2_reg[0x74/2]==0u){
  uint64_t bitmap=UINT64_C(14695981039346656037);
  /* Only the authored 384x224 4-bit bitmap. Unused columns/rows may contain
   * transient upload data and are not part of this background's identity. */
  for(unsigned y=0;y<224u;++y)for(unsigned x=0;x<192u;++x)
   bitmap=(bitmap^s->vdp2_vram[0x40000u+y*256u+x])*UINT64_C(1099511628211);
  /* The standard English 3.0b patch replaces the Zero logo with Alpha.
   * Both independently captured authored bitmaps use the same layout. */
  if(bitmap==UINT64_C(10030408800162249383)||bitmap==UINT64_C(7670335548957793739))return ALPHA_SCENE_MODE_MENU;
 }
 return ALPHA_SCENE_ORIGINAL;
}
