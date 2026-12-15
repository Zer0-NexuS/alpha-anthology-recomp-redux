#pragma once
#include "saturn.h"
#include "vulkan_renderer.h"
enum {ALPHA_OUTCOME_NONE=0,ALPHA_OUTCOME_QUOTE=1,ALPHA_OUTCOME_CONTINUE=2};
static inline unsigned alpha_outcome_scene(const saturn *s,unsigned width){
 if(width!=512u||s->wram_h[0x5da75]!=1||s->wram_h[0x5da78]!=0)return ALPHA_OUTCOME_NONE;
 if(s->wram_h[0x5da79]==2&&s->wram_h[0x5da7d]==4)return ALPHA_OUTCOME_QUOTE;
 if(s->wram_h[0x5da79]==3)return ALPHA_OUTCOME_CONTINUE;
 return ALPHA_OUTCOME_NONE;
}
static inline void alpha_outcome_backing(saturn_vk_vdp1_op *op){
 if(op->kind!=SATURN_VK_VDP1_QUAD||op->textured||op->colr!=0x1ceu||(op->pmod!=0x08c0u&&op->pmod!=0x08e8u))return;
 int lo=op->xy[0],hi=lo,top=op->xy[1],bottom=top;
 for(unsigned n=2;n<8;n+=2){if(op->xy[n]<lo)lo=op->xy[n];if(op->xy[n]>hi)hi=op->xy[n];if(op->xy[n+1]<top)top=op->xy[n+1];if(op->xy[n+1]>bottom)bottom=op->xy[n+1];}
 if(lo!=80||hi!=464||!((top<0&&bottom<=32)||(top>=160&&top<=224&&bottom>=223)))return;
 for(unsigned n=0;n<8;n+=2)if(op->xy[n]!=lo&&op->xy[n]!=hi)return;
 for(unsigned n=0;n<8;n+=2)op->xy[n]=op->xy[n]==lo?0:511;
}
static inline void alpha_quote_decoration(saturn_vk_vdp1_op *op){
 if(op->kind!=SATURN_VK_VDP1_QUAD||!op->textured||op->tw!=16u||op->th!=16u||op->pmod!=0x0880u)return;
 int delta=0;
 /* The two-column banner shares this material and producer position, but
  * its atlas allocation follows the character's localized text. Gen's
  * allocation is 0x680 bytes after Sakura's; an address range split it. */
 if(op->colr==0x71b0u&&(op->xy[0]==82||op->xy[0]==98))delta=-82;
 for(unsigned n=0;n<8;n+=2)op->xy[n]+=delta;
}
static inline int alpha_quote_right_ticker(const saturn_vk_vdp1_op *op){
 return op->kind==SATURN_VK_VDP1_QUAD&&op->textured&&op->tw==16u&&op->th==16u&&op->pmod==0x0880u&&
  (op->colr==0x71c0u||op->colr==0x71d0u)&&(op->xy[0]==400||op->xy[0]==416);
}
static inline uint64_t alpha_quote_tile_identity(const saturn *s,uint32_t chr){
 if(chr>VDP1_VRAM_SZ-128u)return 0;
 uint64_t hash=UINT64_C(14695981039346656037);
 for(unsigned i=0;i<128u;++i)hash=(hash^s->vdp1_vram[chr+i])*UINT64_C(1099511628211);
 return hash;
}
static inline unsigned alpha_quote_container_extensions(const saturn *s,saturn_vk_vdp1_op *op,saturn_vk_vdp1_op out[6],unsigned rightBannerWidth){
 if(op->kind!=SATURN_VK_VDP1_QUAD||!op->textured||op->tw!=16u||op->th!=16u||op->pmod!=0x0880u||op->colr!=0x71b0u||
    (op->xy[0]!=96&&op->xy[0]!=400)||op->xy[1]<128||op->xy[1]>255||
    op->xy[2]-op->xy[0]!=15||op->xy[5]-op->xy[1]!=15||
    op->xy[0]!=op->xy[6]||op->xy[2]!=op->xy[4]||op->xy[1]!=op->xy[3]||op->xy[5]!=op->xy[7])return 0;
 int direction=op->xy[0]==96?-1:1;
 const uint32_t original=op->chr;
 const uint64_t tile=alpha_quote_tile_identity(s,original);
 const int cap=tile==(direction<0?UINT64_C(5924193247612648229):UINT64_C(6740065393703045803));
 if(cap){
  const uint32_t straight=direction<0?original+128u:original-128u;
  if(alpha_quote_tile_identity(s,straight)!=UINT64_C(2594436057779472677))return 0;
  // Keep the rounded cap once at the new boundary; continue the authored
  // straight top edge through its old position, without repeated bumps.
  op->chr=straight;
 }else if(tile!=UINT64_C(1822821708442971429))return 0;
 unsigned used=0;
 for(unsigned i=0;i<6;++i){
  int x=op->xy[0]+direction*int(i+1)*16;
  // The relocated 32-pixel left banner remains above the frame backing;
  // do not cover its lower lettering with newly appended mesh cells.
  const int right=496-int(rightBannerWidth);
  if(x<32||x>right)continue;
  out[used]=*op;for(unsigned n=0;n<8;n+=2)out[used].xy[n]+=direction*int(i+1)*16;++used;
  if(cap&&(x==32||x==right))out[used-1].chr=original;
 }
 return used;
}
