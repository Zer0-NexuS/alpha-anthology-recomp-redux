#pragma once
#include "saturn.h"
#include "vulkan_renderer.h"
/* Retained English and Japanese captures share this announcement atlas. */
static inline int alpha_round_scene(const saturn *s,unsigned width){
 if(width!=512u||s->wram_h[0x5da78]!=0||s->wram_h[0x5da79]!=2||s->wram_h[0x5da7d]!=3)return 0;
 uint64_t hash=UINT64_C(14695981039346656037);
 for(unsigned n=0x9080u;n<0x9a00u;++n)hash=(hash^s->vdp1_vram[n])*UINT64_C(1099511628211);
 return hash==UINT64_C(12613542702673212015);
}
static inline unsigned alpha_round_ribbon(const saturn_vk_vdp1_op *op,unsigned *base){
 if(op->kind!=SATURN_VK_VDP1_QUAD||!op->textured||op->tw!=16u||op->th!=16u||op->pmod!=0x0880u||
    (op->colr!=0x1e0u&&op->colr!=0x71e0u)||(op->flip&3u)||
    op->xy[0]!=op->xy[6]||op->xy[2]!=op->xy[4]||op->xy[2]-op->xy[0]!=15||
    op->xy[1]!=op->xy[3]||op->xy[5]!=op->xy[7]||op->xy[5]-op->xy[1]!=15)return 0;
 if(op->chr>=0x9080u&&op->chr<=0x9180u){*base=0x9080u;return (op->chr-*base)%128u?0:3;}
 if(op->chr>=0x9700u&&op->chr<=0x9980u){*base=0x9700u;return (op->chr-*base)%128u?0:6;}
 return 0;
}
/* ROUND uses a separate three-row backing, not the repeating FIGHT font.
 * Continue the left edge column in its own palette/mesh phase. The right
 * end has a distinct authored straight row. The lettering and round digit retain their native pixels. */
static inline unsigned alpha_round_backing_extensions(const saturn *s,saturn_vk_vdp1_op *op,saturn_vk_vdp1_op out[4]){
 if(s->wram_h[0x5da85]!=1||op->kind!=SATURN_VK_VDP1_QUAD||!op->textured||
    op->tw!=16u||op->th!=16u||op->pmod!=0x0880u||
    (op->colr!=0x1e0u&&op->colr!=0x71e0u)||(op->flip&3u)||
    (op->xy[0]!=64&&op->xy[0]!=432)||
    op->xy[0]!=op->xy[6]||op->xy[2]!=op->xy[4]||op->xy[2]-op->xy[0]!=15||
    op->xy[1]!=op->xy[3]||op->xy[5]!=op->xy[7]||op->xy[5]-op->xy[1]!=15)return 0;
 const int left=op->xy[0]==64;
 if((op->xy[1]==88||op->xy[1]==120)?op->chr!=0xfe00u:
    op->xy[1]!=104||op->chr!=(left?0x10400u:0x10500u))return 0;

 for(unsigned i=0;i<4;++i){
  out[i]=*op;out[i].flip|=12u<<20;if(left&&op->xy[1]==104)out[i].flip|=1u<<24;
  for(unsigned n=0;n<8;n+=2)out[i].xy[n]+=(left?-1:1)*(int)(i+1)*16;
 }
 return 4;
}
