#pragma once
#include "saturn.h"
#include "vulkan_renderer.h"
/* The story frame is authored as palette-indexed 16x16 tiles. Extend only
 * its two solid outer tiles; preserve every central tile, caption, portrait,
 * palette, priority and mesh bit. All colour variants follow their original
 * palette automatically, with no texture resampling or CPU pixel work. */
static inline unsigned alpha_story_container_extensions(const saturn *s,unsigned width,const saturn_vk_vdp1_op *op,saturn_vk_vdp1_op out[8]){
 if(width!=512u||s->wram_h[0x5da75]!=1||s->wram_h[0x5da78]!=0||
    s->wram_h[0x5da79]!=2||s->wram_h[0x5da7d]!=1||s->wram_h[0x5da81]!=0||
    op->kind!=SATURN_VK_VDP1_QUAD||!op->textured||op->tw!=16u||op->th!=16u||op->pmod!=0x0880u||
    (op->flip&3u)||op->xy[0]!=op->xy[6]||op->xy[2]!=op->xy[4]||op->xy[2]-op->xy[0]!=15||
    op->xy[1]!=op->xy[3]||op->xy[5]!=op->xy[7]||op->xy[5]-op->xy[1]!=15||
    (op->xy[0]!=64&&op->xy[0]!=432)||
    (op->chr!=0x6b200u&&op->chr!=0x6b280u))return 0;
 if(!((op->xy[1]>=-16&&op->xy[1]<=32)||(op->xy[1]>=176&&op->xy[1]<=224)))return 0;
 /* The common frame uses these two solid encoded tiles for every fighter.
  * Nearby portrait/name tiles vary by fighter and language, so a hash of
  * the whole allocation incorrectly restricted this treatment to Ryu.
  * Check material identity only; colours still come from the live LUT. */
 for(unsigned n=0;n<128u;++n)
  if(s->vdp1_vram[0x6b200u+n]!=0x66u||s->vdp1_vram[0x6b280u+n]!=0xeeu)return 0;
 const int direction=op->xy[0]==64?-1:1;
 for(unsigned i=0;i<4;++i){out[i]=*op;out[i].flip|=13u<<20;for(unsigned n=0;n<8;n+=2)out[i].xy[n]+=direction*(int)(i+1)*16;}
 return 4;
}
