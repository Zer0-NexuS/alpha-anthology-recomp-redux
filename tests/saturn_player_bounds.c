/* Execute the actual retail edge-clamp block against independent intervals. */
#include "saturn.h"
#include "viewport.h"
#include "sh2_native_registry.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks,cases;
static void check(int ok,const char *text){++checks;if(!ok){fprintf(stderr,"Player-bound check %u: %s\n",checks,text);exit(1);}}
static void put16(saturn *s,unsigned a,int v){unsigned o=a-0x06000000;s->wram_h[o]=(unsigned)v>>8;s->wram_h[o+1]=v;}
static void put32(saturn *s,unsigned a,unsigned v){put16(s,a,v>>16);put16(s,a+2,v);}
static int get16(saturn *s,unsigned a){unsigned o=a-0x06000000;return (short)((unsigned)s->wram_h[o]<<8|s->wram_h[o+1]);}
static void setup(saturn *s,const unsigned char *ram,unsigned player,int x,int origin,unsigned margin,unsigned alias){
 memcpy(s->wram_h,ram,WRAM_H_SIZE);s->master.halted=0;sh2_reset(&s->master,s,0,0x0608e5c0u|alias,0x060ff000);
 sh2 *c=&s->master;for(unsigned i=0;i<15;++i)c->r[i]=0x12340000u+i;
 put32(s,0x060adcc4,player);put32(s,0x06051854,0x06065d6c);put16(s,0x06065d7c,origin);
 s->wram_h[player-0x06000000+14]=2;put32(s,player+16,((unsigned)x<<16)|0x5678u);put16(s,player+184,margin);
 s->wram_h[player-0x06000000+190]=0;
 c->r[4]=player;c->r[5]=margin;c->r[6]=0x06065d6c;c->r[14]=0x060adcc4;c->sr=0xf0;
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 unsigned char *ram=malloc(WRAM_H_SIZE),*before=malloc(WRAM_H_SIZE);saturn *s=calloc(1,sizeof(*s));
 FILE *f=fopen(argv[1],"rb");if(!ram||!before||!s||!f||fread(ram,1,WRAM_H_SIZE,f)!=WRAM_H_SIZE)return 2;fclose(f);saturn_init(s);
 const unsigned players[]={0x0605dbe4,0x0605dfec,0x0605e3f4};
 const int origins[]={-300,0,580,1000};const unsigned margins[]={0,24,48};
 for(unsigned wide=0;wide<2;++wide)for(unsigned enabled=0;enabled<2;++enabled)for(unsigned player=0;player<3;++player)
 for(unsigned origin=0;origin<4;++origin)for(unsigned margin=0;margin<3;++margin)for(unsigned alias=0;alias<2;++alias){
  unsigned width=wide?512:384,p=players[player],m=margins[margin];int pad=enabled&&player<2?((int)width-384)/2:0;
  int lo=origins[origin]-pad+(int)m,hi=origins[origin]+384+pad-(int)m;
  const int positions[]={lo-100,lo-1,lo,lo+1,(lo+hi)/2,hi-1,hi,hi+1,hi+100};
  for(unsigned position=0;position<sizeof(positions)/sizeof(positions[0]);++position){
   int x=positions[position],expected=x<lo?lo:x>hi?hi:x;
   setup(s,ram,p,x,origins[origin],m,alias?0x20000000u:0);
   check(alpha_saturn_viewport_width(s,width)&&alpha_saturn_viewport_features(s,enabled?ALPHA_SATURN_VIEWPORT_PLAYER_BOUNDS:0),"configure guarded native player policy");
   memcpy(before,s->wram_h,WRAM_H_SIZE);unsigned count=0;
   while(s->master.pc!=(0x0608e5dcu|(alias?0x20000000u:0))&&s->master.pc!=(0x0608e62cu|(alias?0x20000000u:0))){
    check(++count<=32&&sh2_step(&s->master)>0,"actual precompiled retail clamp instructions execute");
   }
   check(get16(s,p+16)==expected,"player position follows the requested playfield interval");
   unsigned at=p-0x06000000;check(s->wram_h[at+18]==0x56&&s->wram_h[at+19]==0x78,"original subpixel fraction preserved");
   check(s->wram_h[at+190]==(x<=lo?1:x>=hi?2:0),"original edge contact flag follows the widened boundary");
   before[at+16]=s->wram_h[at+16];before[at+17]=s->wram_h[at+17];before[at+190]=s->wram_h[at+190];
   check(!memcmp(before,s->wram_h,WRAM_H_SIZE),"other game RAM remains unchanged");
   alpha_saturn_viewport_status v;alpha_saturn_viewport_status_get(s,&v);check(!v.fault,"retail code and operand guards pass");++cases;
  }
 }
 /* Verify context changes are caught even after a valid earlier invocation. */
 setup(s,ram,players[0],620,580,24,0);
 check(alpha_saturn_viewport_width(s,512)&&alpha_saturn_viewport_features(s,2),"enable reload guard");
 while(s->master.pc!=0x0608e5cc)check(sh2_step(&s->master)>0,"run valid first overlay invocation");
 alpha_saturn_viewport_status v;alpha_saturn_viewport_status_get(s,&v);check(!v.fault&&s->master.r[4]==80,"first valid invocation widens");
 setup(s,ram,players[0],620,580,24,0);s->wram_h[0x8e5fc]^=1;
 while(s->master.pc!=0x0608e5cc)check(sh2_step(&s->master)>0,"run later changed overlay invocation");
 alpha_saturn_viewport_status_get(s,&v);check(v.fault&&s->master.r[4]==16,"later overlay change faults before widening");
 /* Reject a different overlay before adjusting the intermediate result. */
 setup(s,ram,players[0],620,580,24,0);s->wram_h[0x8e5fc]^=1;
 check(alpha_saturn_viewport_width(s,512)&&alpha_saturn_viewport_features(s,2),"enable code mismatch guard");
 while(s->master.pc!=0x0608e5cc)check(sh2_step(&s->master)>0,"reach guard instruction");
 alpha_saturn_viewport_status_get(s,&v);check(v.fault&&s->master.r[4]==16,"changed overlay faults before widening");
 setup(s,ram,players[0],620,580,24,0);s->master.r[5]=25;
 check(alpha_saturn_viewport_features(s,2),"reset operand guard");
 while(s->master.pc!=0x0608e5cc)check(sh2_step(&s->master)>0,"reach operand guard instruction");
 alpha_saturn_viewport_status_get(s,&v);check(v.fault&&s->master.r[4]==15,"changed boundary operand faults before widening");
 alpha_saturn_viewport_detach(s);
 printf("{\"passed\":true,\"checks\":%u,\"interval_cases\":%u,\"compiled_instructions\":%llu,\"canvas_widths\":[384,512],\"both_players\":true,\"unrelated_objects_unchanged\":true,\"subpixel_preserved\":true,\"unrelated_ram_unchanged\":true}\n",checks,cases,(unsigned long long)alpha_sh2_compiled_instructions);
 free(ram);free(before);free(s);return 0;
}
