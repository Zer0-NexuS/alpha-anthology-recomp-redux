#pragma once
#include "saturn.h"
#include "vulkan_renderer.h"
/* The started-game route is distinct from the raster intro (root 6).
 * Keep portrait, logo and text groups at their authored pixel proportions. */
static inline int alpha_transition_scene(const saturn *s,unsigned width){
 if(width!=512u||s->wram_h[0x5da75]!=1||s->wram_h[0x5da78]!=0)return 0;
 unsigned scene=s->wram_h[0x5da79],step=s->wram_h[0x5da7d];
 // The victory quote exits through step4/substep5-6 before returning to the
 // map. Its first ISM polygons otherwise remain inside the original canvas.
 return (scene==1&&step>=2&&step<=3)||(scene==2&&(step<=2||(step==4&&s->wram_h[0x5da81]>=5)));
}
static inline int alpha_transition_edge(int value,int origin,int target){
 /* Round the shared source edge, rather than each tile's size. Adjacent
  * 16-pixel cells consequently share exactly the same scaled boundary. */
 int64_t n=4*(int64_t(value)-origin)+1;
 return target+int(n>=0?n/3:-((-n+2)/3));
}
static inline int alpha_transition_flat(const saturn_vk_vdp1_op *op){
 return op->kind==SATURN_VK_VDP1_QUAD&&!op->textured&&op->colr==0x1efu&&op->pmod==0x00c0u;
}
static inline int alpha_transition_cell(const saturn_vk_vdp1_op *op){
 return op->kind==SATURN_VK_VDP1_QUAD&&op->textured&&op->tw==16u&&op->th==16u&&op->colr==0x1e0u&&op->pmod==0x0880u&&
    op->xy[0]==op->xy[6]&&op->xy[2]==op->xy[4]&&op->xy[2]-op->xy[0]==15&&
    op->xy[1]==op->xy[3]&&op->xy[5]==op->xy[7]&&op->xy[5]-op->xy[1]==15;
}
static inline void alpha_transition_scale(saturn_vk_vdp1_op *op){
 // Match MAX's horizontal wipe expansion. Preserve authored vertical rows:
 // scaling Y as well magnified and cropped the ISM lettering by one third.
 if(op->textured){
  int left=alpha_transition_edge(op->xy[0],64,0),right=alpha_transition_edge(op->xy[2]+1,64,0)-1;
  op->xy[0]=op->xy[6]=left;op->xy[2]=op->xy[4]=right;
 }else for(unsigned n=0;n<8;n+=2)op->xy[n]=alpha_transition_edge(op->xy[n],64,0);
}
