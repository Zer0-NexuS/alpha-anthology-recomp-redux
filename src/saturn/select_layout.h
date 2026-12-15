#pragma once
#include "saturn.h"
#include "vulkan_renderer.h"
/* Identify the retained select-screen map/font, including English 3.0b.
 * Story scenes reuse this map, so their independent phase is excluded. */
static inline unsigned alpha_selection_title_period(const saturn *s,unsigned width){
 if(width!=512u||s->wram_h[0x5da78]!=0||s->wram_h[0x5da79]!=1||
    (s->vdp2_reg[0x20/2]&3u)!=3u||s->vdp2_reg[0x28/2]!=0x0101u||
    s->vdp2_reg[0x40/2]!=0x1010u||s->vdp2_reg[0x42/2]!=0x1010u||
    s->vdp2_reg[0x44/2]!=0x1111u||s->vdp2_reg[0x46/2]!=0x1111u)return 0;
 uint64_t map=UINT64_C(14695981039346656037),font=map;
 for(unsigned n=0x10000u;n<0x12000u;++n)map=(map^s->vdp2_vram[n])*UINT64_C(1099511628211);
 if(map!=UINT64_C(12118362664786615461))return 0;
 for(unsigned n=0x2c880u;n<0x2e100u;++n)font=(font^s->vdp1_vram[n])*UINT64_C(1099511628211);
 if(font==UINT64_C(11420237218875001096))return 29;
 if(font==UINT64_C(6674123082307784473))return 30;
 return 0;
}
static inline unsigned alpha_select_portrait_role(saturn_vk_vdp1_op *op){
 if(op->kind!=SATURN_VK_VDP1_QUAD||!op->textured||op->tw!=16u||op->th!=16u||op->pmod!=0x0880u||
    ((op->colr&0xf000u)!=0x3000u&&(op->colr&0xf000u)!=0x4000u)||
    (op->colr&0x0fffu)>0x70u||(op->colr&15u))return 0;
 /* Placement follows the complete emitted group's bounds. A fixed shift
  * by the added widescreen margin would crop the original portrait art. */
 // The game switches the LUT bank from 0x4xxx to 0x3xxx when the entrance
 // finishes. The low bank slot identifies the player in either state.
 // Portrait allocations change with the fighter; the adjacent 0x80 slot
 // belongs to the independently positioned animated character, not this art.
 unsigned right=(op->colr&0x0fffu)>=0x40u;
 op->flip|=(right?15u:14u)<<20;return right?15u:14u;
}
static inline void alpha_select_preview_geometry(saturn_vk_vdp1_op *op){
 if(op->kind!=SATURN_VK_VDP1_QUAD||!op->textured||op->tw!=16u||op->th!=16u||op->pmod!=0x0880u)return;
 const unsigned lut=op->colr&0xf000u,player=op->colr&0xfffu;
 if((lut!=0x3000u&&lut!=0x4000u)||(player!=0x80u&&player!=0x90u))return;
 const int delta=player==0x80u?-64:64;
 for(unsigned n=0;n<8;n+=2)op->xy[n]+=delta;
}
/* MAX moves the native ISM and speed cards, their cursor and the vertical
 * name/speed columns by one viewport margin. The roster and title ribbons
 * use separate material sets and retain their original animation. */
static inline void alpha_select_mode_geometry(saturn_vk_vdp1_op *op){
 if(op->kind!=SATURN_VK_VDP1_QUAD||!op->textured||op->tw!=16u||op->th!=16u||op->pmod!=0x0880u)return;
 const unsigned colour=op->colr,chr=op->chr;
 const bool nameColumn=colour==0x51c0u&&chr>=0x2b000u&&chr<0x2c880u;
 const bool modePanel=(colour==0x5140u||colour==0x5150u||colour==0x5180u||
                       colour==0x5190u||colour==0x51a0u)&&chr>=0x30f80u&&chr<0x3f000u;
 if(!nameColumn&&!modePanel)return;
 const int delta=op->xy[0]<256?-64:64;
 for(unsigned n=0;n<8;n+=2)op->xy[n]+=delta;
}
/* One call per row/bank/material batch. The first visible original glyph
 * may follow a blank tile, so recover the 25-cell producer's phase from
 * its actual x coordinate. Preserve each strip's native vertical motion. */
static inline unsigned alpha_select_banner_extensions(const saturn_vk_vdp1_op *op,
                                                       unsigned title_period,
                                                       saturn_vk_vdp1_op out[16]){
 if(op->kind!=SATURN_VK_VDP1_QUAD||!op->textured||op->tw!=16u||op->th!=16u||op->pmod!=0x0880u||
    op->colr!=0x51d0u||(op->flip&3u)||op->xy[0]!=op->xy[6]||op->xy[2]!=op->xy[4]||op->xy[2]-op->xy[0]!=15||
    op->xy[1]!=op->xy[3]||op->xy[5]!=op->xy[7]||op->xy[5]-op->xy[1]!=15||op->xy[0]<48||op->xy[0]>=448)return 0;
 unsigned base;
 int period;
 if(op->chr>=0x2c880u&&op->chr<=0x2d680u&&op->xy[1]>=192&&op->xy[1]<=240){base=0x2c880u;period=(int)title_period;}
 else if(op->chr>=0x2d700u&&op->chr<=0x2e080u&&op->xy[1]>=-16&&op->xy[1]<=16){base=0x2d700u;period=20;}
 else return 0;
 if((op->chr-base)%128u)return 0;
 const int start=48+(op->xy[0]-48)%16;
 const int cell=(op->xy[0]-start)/16;
 const int phase=(int)((op->chr-base)/128u)-cell;
 unsigned used=0;
 for(int side=0;side<2;++side){
  for(int c=side?25:-1;side?start+c*16<512:start+c*16+15>=0;c+=side?1:-1){
   const int index=((phase+c)%period+period)%period;
   // English 3.0b inserts a blank after its 29 title tiles. In VRAM that
   // address is already the top strip's first tile, so emit no draw there.
   if(period==30&&index==29)continue;
   saturn_vk_vdp1_op copy=*op;
   copy.chr=base+(unsigned)index*128u;
   copy.flip|=12u<<20;
   for(unsigned n=0;n<8;n+=2)copy.xy[n]+=(c-cell)*16;
   out[used++]=copy;
  }
 }
 return used;
}
