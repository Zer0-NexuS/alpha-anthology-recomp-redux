/* Private raster specialization. The original hardware raster remains intact.
 * Both consume texture/colour data at the same draw-time instant; this copy
 * writes only host-owned presentation buffers and never executes guest code. */
#define vdp1_gpu_bind alpha_canvas_private_gpu_bind
#define vdp1_gpu_is_bound alpha_canvas_private_gpu_is_bound
#define vdp1_gpu_fb_write alpha_canvas_private_gpu_fb_write
#define vdp1_build_interp alpha_canvas_private_build_interp
#define vdp1_execute alpha_canvas_private_execute
#define vdp1_begin_frame alpha_canvas_private_begin_frame
#define vdp1_tick alpha_canvas_private_tick
#define vdp1_soft_reset alpha_canvas_private_soft_reset
#define vdp1_swap alpha_canvas_private_swap
#define vdp1_erase alpha_canvas_private_erase
#define vdp1_read_reg alpha_canvas_private_read_reg
#define vdp1_write_reg alpha_canvas_private_write_reg
/* The pinned source retains two unused texture-step helpers. Keep warnings
 * strict for this wrapper without editing those upstream functions. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../../third_party/SaturnRecomp/runner/src/vdp1.c"
#pragma GCC diagnostic pop
#undef vdp1_gpu_bind
#undef vdp1_gpu_is_bound
#undef vdp1_gpu_fb_write
#undef vdp1_build_interp
#undef vdp1_execute
#undef vdp1_begin_frame
#undef vdp1_tick
#undef vdp1_soft_reset
#undef vdp1_swap
#undef vdp1_erase
#undef vdp1_read_reg
#undef vdp1_write_reg
#include "hud_layout.h"

static void shade_yellow_fill(vctx *c,const saturn_vk_vdp1_op *op){
 const int left=op->xy[0]<op->xy[4]?op->xy[0]:op->xy[4];
 const int right=op->xy[0]>op->xy[4]?op->xy[0]:op->xy[4];
 const unsigned width=(unsigned)(right-left+1);
 const unsigned right_side=op->grda;
 for(int x=left;x<=right;++x){
  const unsigned column=(unsigned)(right_side?right-x:x-left);
  const uint16_t colour=(uint16_t)alpha_max_yellow_fill(column,width,right_side);
  for(int y=op->xy[1];y<=op->xy[5];++y)put(c,x,y,colour,(uint16_t)op->pmod);
 }
}

static void shade_meter_pixels(vctx *c,const saturn_vk_vdp1_op *op){
 const int top=op->xy[1]+(op->textured?3:0);
 const int bottom=op->textured?op->xy[1]+9:op->xy[5];
 const int left=op->xy[0]<op->xy[4]?op->xy[0]:op->xy[4];
 const int right=op->xy[0]>op->xy[4]?op->xy[0]:op->xy[4];
 for(int y=top;y<=bottom;++y)for(int x=left;x<=right;++x){
  if(x<0||x>=512||y<0||y>=256)continue;
  const unsigned at=(unsigned)(y*512+x)*2u;
  const uint16_t pen=(uint16_t)((unsigned)c->fb[at]<<8|c->fb[at+1]);
  unsigned base=op->grda;
  if(op->textured){
   if(pen!=op->colr+12u&&pen!=op->colr+13u)continue;
   if(pen==op->colr+13u)base>>=16;
  }else if(pen!=op->flat)continue;
  const uint16_t result=(uint16_t)(0x8000u|alpha_power_meter_shade(base,5u,y-top,bottom-top));
  put(c,x,y,result,(uint16_t)op->pmod);
 }
}

void alpha_saturn_canvas_raster(saturn *s,uint8_t *frame,uint8_t *mesh,const saturn_vk_vdp1_op *op){
 vctx c;vctx_init(&c,s);c.fb=frame;c.meshfb=mesh;
 c.sys_x1=op->sys_x1;c.sys_y1=op->sys_y1;
 c.usr_x0=op->usr_x0;c.usr_y0=op->usr_y0;c.usr_x1=op->usr_x1;c.usr_y1=op->usr_y1;
 c.draw_flags=op->flip&(SATURN_VDP1_DIE|SATURN_VDP1_DIL|SATURN_VDP1_FIELD_SELECT);
 if(op->kind==SATURN_VK_VDP1_QUAD&&(op->flip&(1u<<24))){
  for(unsigned y=0;y<op->th;++y){
   int transparent;uint16_t value=texel(&c,op->chr,y*op->tw,0,(uint16_t)op->colr,(uint16_t)op->pmod,&transparent);
   if(!transparent)for(int x=op->xy[0];x<=op->xy[2];++x)put(&c,x,op->xy[1]+y,value,(uint16_t)op->pmod);
  }
 }else if(op->kind==SATURN_VK_VDP1_QUAD&&(op->flip&ALPHA_HUD_MAX_YELLOW_FILL)){
  shade_yellow_fill(&c,op);
 }else if(op->kind==SATURN_VK_VDP1_QUAD){
  quad(&c,op->xy[0],op->xy[1],op->xy[2],op->xy[3],op->xy[4],op->xy[5],op->xy[6],op->xy[7],
   op->chr,op->tw,op->th,(uint16_t)op->colr,(uint16_t)op->pmod,op->grda,
   (uint16_t)op->flat,(int)op->textured,op->flip&3u);
  if(op->flip&ALPHA_HUD_SHADED_FILL)shade_meter_pixels(&c,op);
 }else if(op->kind==SATURN_VK_VDP1_LINE){
  int32_t x0=op->xy[0],y0=op->xy[1],x1=op->xy[2],y1=op->xy[3];
  int32_t n=abs(x1-x0);if(abs(y1-y0)>n)n=abs(y1-y0);if(n<=0)n=1;if(n>4096)n=4096;
  for(int32_t t=0;t<=n;++t)put(&c,x0+(x1-x0)*t/n,y0+(y1-y0)*t/n,(uint16_t)op->colr,(uint16_t)op->pmod);
 }
}

/* The original frame's columns 2..127 and 160..285 are identical complete
 * vertical strips. Insert those strips; retain its caps and central artwork
 * at 1:1. Backings retain their portrait-side artwork and insert an even
 * number of interior checker columns rather than duplicating portrait edges.
 * Texture decode, clipping, mesh and colour calculation use the same helpers
 * as the hardware mirror, at the same command-submission instant. */
int alpha_saturn_canvas_hud_raster(saturn *s,uint8_t *frame,uint8_t *mesh,const saturn_vk_vdp1_op *op,unsigned role){
 if(op->kind!=SATURN_VK_VDP1_QUAD||!op->textured||((op->flip>>8)&15u)||
    (op->pmod&4u)||op->xy[1]!=op->xy[3]||op->xy[5]!=op->xy[7]||
    op->xy[0]!=op->xy[6]||op->xy[2]!=op->xy[4]||
    op->xy[2]-op->xy[0]!=(int)op->tw-1||op->xy[5]-op->xy[1]!=(int)op->th-1)return 0;
 int left=op->xy[0];unsigned width;
 if(role==ALPHA_HUD_FRAME){
  if(op->tw!=288||op->th!=24||(op->flip&3u))return 0;
  left-=80;width=448;
 }else if(role==ALPHA_HUD_BACK_LEFT||role==ALPHA_HUD_BACK_RIGHT){
  if(op->tw!=192||op->th!=22)return 0;
  if(role==ALPHA_HUD_BACK_LEFT)left-=80;
  width=272;
 }else return 0;
 vctx c;vctx_init(&c,s);c.fb=frame;c.meshfb=mesh;
 c.sys_x1=op->sys_x1;c.sys_y1=op->sys_y1;
 c.usr_x0=op->usr_x0;c.usr_y0=op->usr_y0;c.usr_x1=op->usr_x1;c.usr_y1=op->usr_y1;
 c.draw_flags=op->flip&(SATURN_VDP1_DIE|SATURN_VDP1_DIL|SATURN_VDP1_FIELD_SELECT);
 int replace=(op->pmod&0x0503u)==0;
 for(unsigned y=0;y<op->th;++y){
  unsigned ty=(op->flip&2u)?op->th-1u-y:y;
  for(unsigned x=0;x<width;++x){
   unsigned tx;
   if(role==ALPHA_HUD_FRAME){
    tx=x<64?x:x<144?63:x<304?x-80:x<384?223:x-160;
   }else if(role==ALPHA_HUD_BACK_LEFT)tx=x<64?x:x<144?64+((x-64)&1):x-80;
   else tx=x<128?x:x<208?127-((207-x)&1):x-80;
   if(op->flip&1u)tx=op->tw-1u-tx;
   int transparent;uint16_t color=texel(&c,op->chr,ty*op->tw+tx,tx,(uint16_t)op->colr,(uint16_t)op->pmod,&transparent);
   if(transparent)continue;
   int px=(left+(int)x)&0x7ff,py=(op->xy[1]+(int)y)&0x7ff;
   if(replace)put_replace(&c,px,py,color);else put(&c,px,py,color,(uint16_t)op->pmod);
  }
 }
 return 1;
}
