/* Isolated execution of the original descriptor-list drawing routine. A render
 * fixture supplies its code/data only; this does not resume a saved game. */
#include "saturn.h"
#include "viewport.h"
#include "sh2_native_registry.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
static void check(int ok,const char *why){++checks;if(!ok){fprintf(stderr,"Meter check %u: %s\n",checks,why);exit(1);}}
static unsigned word(const unsigned char *p,unsigned a){return (unsigned)p[a]<<8|p[a+1];}
static void put16(saturn *s,unsigned a,int value){unsigned o=a-0x06000000u;s->wram_h[o]=(unsigned)value>>8;s->wram_h[o+1]=value;}
static void put32(saturn *s,unsigned a,unsigned value){put16(s,a,value>>16);put16(s,a+2,value);}
typedef struct {saturn *s;unsigned commands;alpha_saturn_viewport_status policy;} result;
static void prepare_style(saturn *s,int style){
 /* Exercise all three original signed style branches with a legal gauge
  * value. This invokes retail layout code; no meter geometry is recreated. */
 for(unsigned side=0;side<2;++side){
  s->wram_h[0x7030]=(unsigned char)style;
  sh2_reset(&s->master,s,0,0x0603b29e,0x06007f00);sh2 *c=&s->master;c->sr=0xf0;c->pr=0x06007f80;
  c->r[4]=0x06007000;c->r[5]=side?0x0607c6e4:0x0607c60c;c->r[6]=144;c->r[7]=side;
  unsigned steps=0;
  while(c->pc!=0x06007f80)check(++steps<100000&&sh2_step(c)>0,"execute original meter-style construction");
 }
}
static result draw(const saturn *fixture,unsigned width,unsigned flags,unsigned hardware,int style){
 result out={0};saturn *s=malloc(sizeof(*s));check(s!=NULL,"allocate drawing fixture");memcpy(s,fixture,sizeof(*s));out.s=s;
 s->vdp2_reg[0]=0x8000u|(hardware==352);s->cur=NULL;s->pending_ckchg=0;s->scu_ipend=0;
 put16(s,0x060793b0,-(384-(int)hardware)/2);put16(s,0x060793b2,-20);put16(s,0x060694fc,0);
 put32(s,0x06007000+28,0x0607c4b4);
 prepare_style(s,style);
 sh2_reset(&s->master,s,0,0x060169e6,0x06007f00);sh2 *c=&s->master;c->sr=0xf0;c->pr=0x06007f80;c->r[4]=0x06007000;
 for(unsigned n=8;n<15;++n)c->r[n]=0x12340000u+n;
 check(alpha_saturn_viewport_width(s,width)&&alpha_saturn_viewport_features(s,flags|ALPHA_SATURN_VIEWPORT_CULLING),"configure drawing viewport");
 unsigned n=0;
 while(c->pc!=0x06007f80){
  check(++n<100000&&sh2_step(c)>0,"execute original compiled descriptor renderer");
  alpha_saturn_viewport_status_get(s,&out.policy);check(!out.policy.fault,"meter drawing context/operand guards pass");
 }
 check(c->r[15]==0x06007f00&&c->pr==0x06007f80,"original stack and return address preserved");
 for(unsigned r=8;r<15;++r)check(c->r[r]==0x12340000u+r,"callee-saved registers preserved");
 out.commands=word(s->wram_h,0x694fc);check(out.commands>0&&out.commands<256,"valid original command count");
 check((short)word(s->wram_h,0x793b0)==-(384-(int)hardware)/2,"drawing origin restored after all components");
 return out;
}
static void release(result *r){alpha_saturn_viewport_detach(r->s);free(r->s);}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 saturn *fixture=malloc(sizeof(*fixture));FILE *f=fopen(argv[1],"rb");
 if(!fixture||!f||fread(fixture,1,sizeof(*fixture),f)!=sizeof(*fixture))return 2;
 fclose(f);
 unsigned moved[2]={0},commands=0;
 for(int style=-1;style<=1;++style)for(unsigned hw=0;hw<2;++hw)for(unsigned wide=0;wide<2;++wide){
  unsigned width=wide?512:384,hardware=hw?352:320;
  result before=draw(fixture,width,0,hardware,style),after=draw(fixture,width,ALPHA_SATURN_VIEWPORT_METERS,hardware,style);
  check(before.commands==after.commands,"meter placement preserves command count");commands+=before.commands;
  if(!wide){
   check(!memcmp(before.s->wram_h,after.s->wram_h,WRAM_H_SIZE),"384 mode leaves all game RAM exact");
   check(!memcmp(before.s->master.r,after.s->master.r,sizeof(before.s->master.r))&&before.s->master.sr==after.s->master.sr&&before.s->master.cycles==after.s->master.cycles,"384 mode preserves CPU results and clocks");
  }else{
   check(after.policy.meter_components[0]>0&&after.policy.meter_components[1]>0,"both players moved as semantic meter components");
   check(after.policy.meter_restored==after.policy.meter_components[0]+after.policy.meter_components[1],"every scoped drawing offset restored");
   int left_edge=10000,right_edge=-10000;
   for(unsigned i=0;i<before.commands;++i){
    const unsigned char *a=before.s->wram_h+0x69500+i*32,*b=after.s->wram_h+0x69500+i*32;unsigned kind=word(a,0)&15u;
    check(kind==0||kind==4,"expected original meter primitive type");
    check(!memcmp(a,b,12),"texture, palette, size, flags and links unchanged");
    int dx=(short)word(b,12)-(short)word(a,12);check(dx==-72||dx==72,"complete meter primitive shifted to the viewport edge");++moved[dx>0];
    int lo=(short)word(b,12),hi=lo;
    if(kind==0)hi+=((word(b,10)>>8)&63u)*8u;
    else{for(unsigned at=16;at<=24;at+=4){int x=(short)word(b,at);if(x<lo)lo=x;if(x>hi)hi=x;}++hi;}
    lo+=(512-(int)hardware)/2;hi+=(512-(int)hardware)/2;
    if(dx<0&&lo<left_edge)left_edge=lo;
    if(dx>0&&hi>right_edge)right_edge=hi;
    for(unsigned offset=12;offset<32;offset+=2){
     int is_x=offset==12||(kind==4&&(offset==16||offset==20||offset==24));
     check(is_x?(short)word(b,offset)-(short)word(a,offset)==dx:word(a,offset)==word(b,offset),"only horizontal geometry changes; polygons move without scaling");
    }
   }
   if(left_edge!=0||right_edge!=512)fprintf(stderr,"EDGE style=%d hardware=%u left=%d right=%d\n",style,hardware,left_edge,right_edge);
   check(left_edge==0&&right_edge==512,"all original ISM super groups meet both viewport edges");
   /* Ignore returned stack scratch and emitted packets; descriptors, camera,
    * players, palette tables and every other high-RAM byte remain exact. */
   memcpy(after.s->wram_h+0x7a00,before.s->wram_h+0x7a00,0x500);
   memcpy(after.s->wram_h+0x69500,before.s->wram_h+0x69500,before.commands*32u);
   check(!memcmp(before.s->wram_h,after.s->wram_h,WRAM_H_SIZE),"world, source descriptors and all other game RAM unchanged");
  }
  release(&before);release(&after);
 }
 /* Finish a pending component even if the overlay changed its feature flags. */
 saturn *guard=malloc(sizeof(*guard));check(guard!=NULL,"allocate guard fixture");memcpy(guard,fixture,sizeof(*guard));
 guard->vdp2_reg[0]=0x8001;guard->pending_ckchg=0;guard->scu_ipend=0;put16(guard,0x060793b0,-16);
 sh2_reset(&guard->master,guard,0,0x06016a38,0x06007f00);guard->master.sr=0xf0;
 guard->master.r[14]=0x0607c4bc;guard->master.r[13]=44;
 check(alpha_saturn_viewport_width(guard,512)&&alpha_saturn_viewport_features(guard,4),"enable pending-scope check");
 check(sh2_step(&guard->master)>0&&(short)word(guard->wram_h,0x793b0)==-88,"compiled descriptor begin applies the flush left offset");
 check(alpha_saturn_viewport_features(guard,0),"change features while a component is pending");guard->master.pc=0x06016a4c;
 check(sh2_step(&guard->master)>0&&(short)word(guard->wram_h,0x793b0)==-16,"compiled descriptor end restores after feature change");
 check(alpha_saturn_viewport_features(guard,4),"enable auxiliary-record check");
 guard->master.r[14]=0x0607c51c;guard->master.r[13]=40;guard->wram_h[0x7c51d]=1;guard->master.pc=0x06016a38;
 check(sh2_step(&guard->master)>0&&(short)word(guard->wram_h,0x793b0)==-16,"unclassified auxiliary record keeps its original origin");
 guard->master.r[14]=0x0607c4bc;guard->master.r[13]=44;guard->master.pc=0x06016a38;put16(guard,0x060793b0,-15);
 check(sh2_step(&guard->master)>0,"execute unexpected-origin guard");alpha_saturn_viewport_status policy;alpha_saturn_viewport_status_get(guard,&policy);
 check(policy.fault&&(short)word(guard->wram_h,0x793b0)==-15,"unexpected origin faults before translation");
 alpha_saturn_viewport_detach(guard);free(guard);
 printf("{\"passed\":true,\"checks\":%u,\"commands_compared\":%u,\"left_primitives_moved\":%u,\"right_primitives_moved\":%u,\"original_style_branches\":[-1,0,1],\"normal_mode_exact\":true,\"textures_and_sizes_exact\":true,\"world_and_descriptors_exact\":true,\"pending_scope_restored_after_disable\":true,\"auxiliaries_unchanged\":true,\"super_groups_flush_to_viewport_edges\":true}\n",checks,commands,moved[0],moved[1]);
 free(fixture);return 0;
}
