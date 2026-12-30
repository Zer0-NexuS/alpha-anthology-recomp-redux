#pragma once
#include "saturn.h"
/* Classify battle/attract independently of player identity. Background
 * travel profiles retain native dot scale and vertical framing. No stage
 * classification authorizes a cover zoom or a change to fighter movement. */
static inline int alpha_saturn_battle_scene(const saturn *s,unsigned width){
 if(width!=512u||s->wram_h[0x5da78]!=0)return 0;
 if(s->wram_h[0x5da79]==2&&s->wram_h[0x5da7d]==3)return 1;
 /* Attract gameplay runs under DEMO's own state machine. Fresh no-input
  * captures on both bridge and Gen stages use 8 / 1 / 1 / 0, while normal
  * matches use 2 / 3. Ranking (10), title (6), and demo setup must retain
  * their own presentation. This is independent of fighter or stage ID. */
 return s->wram_h[0x5da75]==8&&s->wram_h[0x5da79]==1&&
        s->wram_h[0x5da7d]==1&&s->wram_h[0x5da81]==0;
}
// Super finish selects the alternate NBG1 map pair. A normal finish
// has the same round phase but leaves the stage pages selected.
static inline int alpha_saturn_finish_plate(const saturn *s,unsigned width){
 return alpha_saturn_battle_scene(s,width) && s->wram_h[0x5da81]==4 &&
        (s->vdp2_reg[0x20/2]&2u) &&
        s->vdp2_reg[0x44/2]==0x1410u && s->vdp2_reg[0x46/2]==0x1410u;
}
static inline unsigned alpha_saturn_far_backdrop(const saturn *s,unsigned width){
 if(!alpha_saturn_battle_scene(s,width))return 0;
 unsigned best=8,mask=0,enabled=0;
 for(unsigned n=0;n<4;++n){
  unsigned priority=(s->vdp2_reg[(n<2?0xf8:0xfa)/2]>>((n&1u)*8u))&7u;
  if(!(s->vdp2_reg[0x20/2]&(1u<<n))||!priority)continue;
  ++enabled;if(priority<best){best=priority;mask=1u<<n;}
 }
 return enabled>=2?mask:0;
}
