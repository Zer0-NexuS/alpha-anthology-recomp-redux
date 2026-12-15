#pragma once
#include "saturn.h"
#include "vulkan_renderer.h"
/* The authored Ten symbol is offset from the burst's centre. Identify only
 * its resident sprite atlas and palette family; move the complete group in
 * the wide presentation stream. Original commands/readbacks stay untouched. */
static inline int alpha_intro_kanji_scene(const saturn *s,unsigned width,int intro){
 if(width!=512u||!intro||(s->vdp2_reg[0x20/2]&31u)!=7u||s->vdp2_reg[0x28/2]!=0x0101u||s->vdp2_reg[0x80/2]!=0x0210u||s->vdp2_reg[0x84/2]!=0x0310u)return 0;
 uint64_t hash=UINT64_C(14695981039346656037);
 for(unsigned n=0x73a00u;n<0x73c00u;++n)hash=(hash^s->vdp1_vram[n])*UINT64_C(1099511628211);
 return hash==UINT64_C(3722032431732775728);
}
static inline int alpha_intro_kanji_geometry(const saturn *s,unsigned width,int intro,saturn_vk_vdp1_op *op){
 if(op->kind!=SATURN_VK_VDP1_QUAD||!op->textured||op->tw!=16u||op->th!=16u||op->pmod!=0x0880u||
    (op->colr!=0x4050u&&op->colr!=0x4060u&&op->colr!=0x40f0u)||op->chr<0x73a00u||op->chr>=0x78b00u||(op->chr-0x73a00u)%128u||!alpha_intro_kanji_scene(s,width,intro))return 0;
 for(unsigned n=0;n<8;n+=2){op->xy[n]-=20;op->xy[n+1]+=18;}
 op->flip|=13u<<20;return 1;
}
