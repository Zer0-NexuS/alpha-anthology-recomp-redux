#pragma once
#include "retail_stage_view.h"
#include "vulkan_renderer.h"

static inline unsigned alpha_decor_word(const uint8_t *p){return (unsigned)p[0]<<8|p[1];}
static inline uint32_t alpha_decor_long(const uint8_t *p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static inline const uint8_t *alpha_decor_cart(const saturn *s,uint32_t address,unsigned bytes){
 if(address<0x02400000u||address>0x02800000u||bytes>0x02800000u-address)return 0;
 return s->alpha_dram4+address-0x02400000u;
}
/* STG02 reuses one actor for two original hanging ornaments. Its 352-dot
 * camera switches that actor before the left ornament leaves a 512-dot
 * view. Retain the original left frame while the actor draws its right
 * frame. Geometry, texture indices and CLUTs come from the loaded stage;
 * no new scenery, mirrored texture, or source-machine drawing is involved. */
static inline unsigned alpha_saturn_cave_left_extensions(const saturn *s,unsigned width,
                                                         const saturn_vk_vdp1_op *erase,saturn_vk_vdp1_op out[64]){
 if(erase->kind!=SATURN_VK_VDP1_ERASE||erase->xy[0]!=0||erase->xy[1]!=0||erase->xy[2]!=512||erase->xy[3]!=223||
    !alpha_saturn_battle_scene(s,width)||alpha_saturn_stage_fingerprint(s)!=0x543fd016u)return 0;
 const uint8_t *actor=s->wram_h+0x639d4u,*left=s->wram_h+0xb1fd0u,*loader=s->wram_h+0x5d3e8u;
 if(actor[0]!=1||actor[4]!=1||alpha_decor_long(actor+0x1c)!=0x060b1f9cu||
    alpha_decor_word(left+2)!=320u||alpha_decor_word(left+4)!=208u||alpha_decor_word(actor+0x26)!=8u)return 0;
 const uint8_t *frame=alpha_decor_cart(s,alpha_decor_long(loader+0x30)+10u,10);
 if(!frame||frame[0]!=4u||frame[6]!=3u||alpha_decor_word(frame+2)||alpha_decor_word(frame+4))return 0;
 const unsigned groups=unsigned(frame[6])+1u;
 const uint8_t *cells=alpha_decor_cart(s,alpha_decor_long(loader+0x34)+alpha_decor_word(frame+8)*8u,groups*8u);
 const uint32_t tileMap=alpha_decor_long(loader+0x38),texture=alpha_decor_long(loader+0x2c)&(VDP1_VRAM_SZ-1u);
 if(!cells||texture!=0x23000u)return 0;
 const int depth=(int16_t)alpha_decor_word(s->wram_h+0x65f0c)+(int16_t)alpha_decor_word(s->wram_h+0x65d80)-
                 (int16_t)alpha_decor_word(s->wram_h+0x5dae8)-(int16_t)alpha_decor_word(actor+0x26)-1;
 if(depth<0||depth>=4096)return 0;
 const int project=(int16_t)alpha_decor_word(s->wram_h+0xb5000u+unsigned(depth)*4u);
 const int x=(int16_t)alpha_decor_word(left+2)-(int16_t)alpha_decor_word(s->wram_h+0x65d7c)-16-project+80;
 const int y=256-((int16_t)alpha_decor_word(left+4)+(int16_t)alpha_decor_word(s->wram_h+0x5dae8)-
                  (int16_t)alpha_decor_word(s->wram_h+0x65d80))-16;
 unsigned count=0;
 for(unsigned group=0;group<groups;++group){
  const uint8_t *cell=cells+group*8u;const unsigned attr=alpha_decor_word(cell+6);
  if(attr&0x60u)return 0;
  const unsigned nx=((attr>>12)&15u)+1u,ny=((attr>>8)&15u)+1u;
  const uint8_t *rows=alpha_decor_cart(s,tileMap+alpha_decor_word(cell+4)*2u,ny*2u);if(!rows)return 0;
  const int baseX=x+(int16_t)alpha_decor_word(cell),baseY=y+(int16_t)alpha_decor_word(cell+2);
  for(unsigned row=0;row<ny;++row)for(unsigned column=0;column<nx;++column){
   int dx=baseX+int(column)*16,dy=baseY+int(row)*16;
   if(dx+15<0||dx>511||dy+15<0||dy>223)continue;
   const unsigned chr=texture+(alpha_decor_word(rows+row*2u)+column)*128u;
   if(count>=64||chr>VDP1_VRAM_SZ-128u)return 0;
   saturn_vk_vdp1_op op={0};op.kind=SATURN_VK_VDP1_QUAD;op.target=erase->target;
   op.xy[0]=op.xy[6]=dx;op.xy[2]=op.xy[4]=dx+15;op.xy[1]=op.xy[3]=dy;op.xy[5]=op.xy[7]=dy+15;
   op.chr=chr;op.tw=op.th=16u;op.colr=alpha_decor_word(actor+0x18)|((attr&31u)<<4);op.pmod=0x0880u;op.textured=1;
   op.sys_x1=op.usr_x1=511;op.sys_y1=op.usr_y1=223;out[count++]=op;
  }
 }
 return count;
}
