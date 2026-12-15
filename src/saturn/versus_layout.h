#pragma once
#include "saturn.h"
#include "vulkan_renderer.h"
/* The versus portrait banks are separate from character selection. Identify
 * their common frame before moving either player's complete tile group. */
static inline int alpha_versus_scene(const saturn *s,unsigned width){
 if(width!=512u||s->wram_h[0x5da78]!=0||s->wram_h[0x5da79]!=2||
    s->wram_h[0x5da7d]!=2||s->wram_h[0x5da81]>1||
    (s->vdp2_reg[0x20/2]&3u)!=3u||s->vdp2_reg[0x28/2]!=0x0101u||
    s->vdp2_reg[0x40/2]!=0x1010u||s->vdp2_reg[0x42/2]!=0x1010u||
    s->vdp2_reg[0x44/2]!=0x1111u||s->vdp2_reg[0x46/2]!=0x1111u)return 0;
 uint64_t map=UINT64_C(14695981039346656037),frame=map;
 for(unsigned n=0x10000u;n<0x12000u;++n)map=(map^s->vdp2_vram[n])*UINT64_C(1099511628211);
 if(map!=UINT64_C(12118362664786615461))return 0;
 for(unsigned n=0x49080u;n<0x4a400u;++n)frame=(frame^s->vdp1_vram[n])*UINT64_C(1099511628211);
 return frame==UINT64_C(7784349589887706819)||frame==UINT64_C(10933567636110036192);
}
static inline unsigned alpha_versus_geometry(saturn_vk_vdp1_op *op){
 if(op->kind!=SATURN_VK_VDP1_QUAD||!op->textured||op->tw!=16u||op->th!=16u||op->pmod!=0x0880u)return 0;
 int side=-1;
 if(op->colr>=0x7000u&&op->colr<=0x7070u&&!(op->colr&15u))side=op->colr>=0x7040u;
 else if(op->chr>=0x48f80u&&op->chr<=0x49480u&&(op->colr==0x70c0u||op->colr==0x70d0u))side=op->colr==0x70d0u;
 else if(op->xy[1]==200&&(op->chr<0x48a80u||op->chr>0x48f00u)&&(op->colr==0x71b0u||op->colr==0x71c0u))side=op->colr==0x71c0u;
 if(side<0)return 0;
 for(unsigned n=0;n<8;n+=2)op->xy[n]+=side?64:-64;
 return unsigned(side)+1;
}
/* The outer bar cell has one constant palette index per horizontal row.
 * Repeating that cell extends its gradient without changing the pixel grid. */
static inline unsigned alpha_versus_bar_extensions(const saturn_vk_vdp1_op *op,saturn_vk_vdp1_op out[4]){
 if(op->kind!=SATURN_VK_VDP1_QUAD||!op->textured||op->tw!=16u||op->th!=16u||op->pmod!=0x0880u||
    op->chr!=0x48a80u||op->colr!=0x71b0u||op->xy[1]!=200||op->xy[3]!=200||op->xy[5]!=215||op->xy[7]!=215||
    op->xy[0]!=op->xy[6]||op->xy[2]!=op->xy[4]||op->xy[2]-op->xy[0]!=15||
    (op->xy[0]!=64&&op->xy[0]!=432))return 0;
 const int direction=op->xy[0]==64?-1:1;
 for(unsigned i=0;i<4;++i){out[i]=*op;for(unsigned n=0;n<8;n+=2)out[i].xy[n]+=direction*int(i+1)*16;}
 return 4;
}
