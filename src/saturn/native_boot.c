/* Native startup and documented Saturn system-library ABI. The original disc
 * supplies the game program/assets only; system services below are host C.
 * See SEGA System Program User's Manual, guide and reference, 1997:
 * https://www.infochunk.com/saturn/segahtml_en/prgg/sysg/prog/hon/p01_10.htm
 * https://www.infochunk.com/saturn/segahtml_en/prgg/sysg/prog/hon/p02_11.htm
 * Unknown services stop visibly rather than returning fabricated success. */
#include "native_boot.h"
#include "native_save.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define SYSTEM_IRQ (ALPHA_SATURN_SYSTEM_BASE+0x1000u)
#define SYSTEM_RETURN (ALPHA_SATURN_SYSTEM_BASE+0x2000u)
#define SYSTEM_DUMMY (ALPHA_SATURN_SYSTEM_BASE+0x3000u)
#define SYSTEM_SLAVE (ALPHA_SATURN_SYSTEM_BASE+0x4000u)
#define MASK_VALUE 0x06000348u
typedef struct {saturn *s;uint64_t calls[128],interrupts[128];uint32_t handlers[32],priorities[32];unsigned char semaphores[256];} system_state;
static system_state instances[8];
static system_state *state(saturn *s){for(unsigned i=0;i<8;++i)if(instances[i].s==s)return &instances[i];return NULL;}
void alpha_saturn_system_detach(saturn *s){system_state *p=state(s);if(p)memset(p,0,sizeof(*p));}
static int stopped(sh2 *c,const char *why){
 fprintf(stderr,"NATIVE_SYSTEM_STOP core=%d pc=%08x pr=%08x r4=%08x r5=%08x: %s\n",c->is_slave,c->pc,c->pr,c->r[4],c->r[5],why);
 c->halted=1;c->fault_pc=c->pc;c->fault=why;return 0;
}
static void push(sh2 *c,uint32_t value){c->r[15]-=4;bus_w32(c->sys,c->r[15],value);}
static uint32_t pop(sh2 *c){uint32_t n=bus_r32(c->sys,c->r[15]);c->r[15]+=4;return n;}
static void exception_return(sh2 *c){
 c->pc=pop(c);c->sr=pop(c)&0x3f3u;c->sleeping=0;
 if(c->sys->irq_depth>0)--c->sys->irq_depth;
 if(!c->sys->irq_depth){c->sys->irqall_valid=0;c->sys->irqsave_valid=0;}
 c->cycles+=4;
}
int alpha_saturn_skip_movie(sh2 *c){
 /* MOVIE.Z's public call is synchronous and restores its input/display flags
  * before returning. Skipping the entire call leaves those flags untouched;
  * no decoder, movie resource reads or playback waits are started. A complete
  * resident-file fingerprint prevents confusing later player code at the
  * same WRAM address with this one module. */
 if(c->is_slave||!c->sys->hle_active||(c->pc&0x07ffffffu)!=0x00200000u)return 0;
 uint64_t hash=UINT64_C(14695981039346656037);
 for(unsigned i=0;i<28378u;++i){hash^=c->sys->wram_l[i];hash*=UINT64_C(1099511628211);}
 if(hash!=UINT64_C(0x6495ce7454dcd93c))return 0;
 fprintf(stderr,"NATIVE_FMV_SKIPPED entry=%08x return=%08x\n",c->pc,c->pr);
 c->pc=c->pr;c->r[0]=0;c->cycles+=2;return 1;
}
void alpha_saturn_system_cpu_reset(sh2 *c){
 if(!c->sys->hle_active||!state(c->sys))return;
 c->vbr=c->is_slave?0x06000400u:0x06000000u;
 /* The application ABI enters with the SH-2 cache enabled. Private slave
  * instruction lines are significant when the title replaces an overlay. */
 c->onchip[0x92]=1;
 /* FRT capture is the documented inter-CPU interrupt, vector 0x64, level 15. */
 c->onchip[0x60]=0x0f;c->onchip[0x61]=0;
 c->onchip[0x62]=0x60;c->onchip[0x63]=0x61;
 c->onchip[0x64]=0x62;c->onchip[0x65]=0x63;
 c->onchip[0x66]=0x64;c->onchip[0x67]=0x65;
 c->onchip[0x68]=0x66;
 c->onchip[0xe4]=0x68;c->onchip[0xe5]=0x69;
 c->onchip[0x10f]=0x6e;c->onchip[0x1a3]=0x6d;c->onchip[0x1ab]=0x6c;
 c->onchip[0x1e1]=0xf1;c->onchip[0x1e8]=c->onchip[0x1e9]=0x55;
 c->onchip[0x1ed]=0x78;c->onchip[0x1f1]=8;c->onchip[0x1f9]=0x36;
 if(c->is_slave)c->sr=0;
}
int alpha_saturn_native_boot(saturn *s,disc *d,iso_fs *fs,char *error,size_t size){
 const iso_entry *entry=NULL;
 for(int i=0;i<fs->nentries;++i)if(!fs->entries[i].is_dir&&!strcmp(fs->entries[i].path,"/1STREAD.PRG"))entry=&fs->entries[i];
 if(!entry||entry->size!=479260u){snprintf(error,size,"Unsupported Saturn game program");return 0;}
 size_t bytes=0;void *program=iso_extract(d,entry,&bytes);
 if(!program||bytes!=entry->size){free(program);snprintf(error,size,"Cannot read Saturn game program");return 0;}
 system_state *p=NULL;for(unsigned i=0;i<8;++i)if(!instances[i].s){p=&instances[i];break;}
 if(!p){free(program);snprintf(error,size,"Cannot allocate native system services");return 0;}
 memset(p,0,sizeof(*p));p->s=s;
 memcpy(s->wram_h+0x8000,program,bytes);free(program);
 /* The title's authored executable entry is 0600D000. 06008000 is its load
  * base, whose first pages are zero/data, not executable instructions. */
 const unsigned char entry_words[]={0xd0,0x02,0x6f,0x03,0xd0,0x02,0x40,0x2b};
 if(memcmp(s->wram_h+0xd000,entry_words,sizeof(entry_words))){snprintf(error,size,"Saturn executable entry differs");alpha_saturn_system_detach(s);return 0;}
 s->hle_active=1;
 for(unsigned v=0;v<128;++v){
  uint32_t target=SYSTEM_IRQ+v*4u;
  bus_w32(s,0x06000000u+v*4u,target);bus_w32(s,0x06000400u+v*4u,target);
 }
 for(unsigned slot=0x200;slot<0x400;slot+=4)bus_w32(s,0x06000000u+slot,ALPHA_SATURN_SYSTEM_BASE+slot-0x200);
 bus_w32(s,0x06000250u,0);bus_w32(s,0x06000254u,0x06002100u);
 bus_w32(s,MASK_VALUE,0xffffffffu);s->scu_reg[0xa0/4]=0xffffffffu;
 static const unsigned levels[32]={15,14,13,12,11,10,9,8,8,6,6,5,3,2,0,0,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7};
 for(unsigned v=0;v<32;++v){
  uint32_t mask=v<14?(0xffffu<<v)&0xffffu:0xfe00u;
  p->priorities[v]=(levels[v]<<20)|mask;p->handlers[v]=SYSTEM_DUMMY;
 }
 bus_w32(s,0x06000324u,0);bus_w32(s,0x06000210u,0x06000c00u);
 bus_w32(s,0x06000244u,1); /* Japan area ID, as verified in the disc header. */
 s->slave_entry=SYSTEM_SLAVE;s->slave_sp=0x06002000u;
 /* Initialize the mounted asset reader through its command interface and
  * acknowledge insertion before the game's first periodic-status request. */
 bus_w16(s,0x25890008u,0xffdfu);
 bus_w16(s,0x25890018u,0x0400u);bus_w16(s,0x2589001cu,0);
 bus_w16(s,0x25890020u,0);bus_w16(s,0x25890024u,0);
 (void)bus_r16(s,0x25890018u);(void)bus_r16(s,0x2589001cu);
 (void)bus_r16(s,0x25890020u);(void)bus_r16(s,0x25890024u);
 sh2_reset(&s->master,s,0,0x0600d000u,0x06088000u);alpha_saturn_system_cpu_reset(&s->master);
 s->master.sr=0;s->irq_clobber_reg=-1;s->trace_enabled=0;
 return 1;
}
int alpha_saturn_system_step(sh2 *c){
 saturn *s=c->sys;system_state *p=state(s);uint32_t pc=c->pc&0x07ffffffu;
 if(!p)return stopped(c,"Native system context is unavailable");
 if(pc==SYSTEM_SLAVE){
  uint32_t entry=bus_r32(s,0x06000250u),sp=bus_r32(s,0x06000254u);
  if(entry<0x06000000u||entry>=0x06100000u){c->cycles=c->run_target;return 1;}
  c->pc=entry;c->r[15]=sp?sp:0x06002000u;c->sr=0;return 1;
 }
 if(pc==SYSTEM_DUMMY){c->pc=c->pr;c->cycles+=2;return 1;}
 if(pc==SYSTEM_RETURN){
  c->gbr=pop(c);c->pr=pop(c);c->r[7]=pop(c);c->r[6]=pop(c);c->r[5]=pop(c);c->r[4]=pop(c);
  uint32_t mask=pop(c);c->r[3]=pop(c);c->r[2]=pop(c);c->r[1]=pop(c);c->r[0]=pop(c);
  bus_w32(s,MASK_VALUE,mask);s->scu_reg[0xa0/4]=mask;exception_return(c);return 1;
 }
 if(pc>=SYSTEM_IRQ&&pc<SYSTEM_IRQ+512u){
  unsigned v=(pc-SYSTEM_IRQ)/4u;++p->interrupts[v];
  if(p->interrupts[v]==1)fprintf(stderr,"NATIVE_SYSTEM_IRQ vector=%02x return=%08x\n",v,bus_r32(s,c->r[15]));
  if(v<0x40||v>=0x60){
   if(v==4||v==6||v==9||v==10)return stopped(c,"Unhandled native game exception");
   exception_return(c);return 1;
  }
  uint32_t handler=p->handlers[v-0x40],mask=bus_r32(s,MASK_VALUE),priority=p->priorities[v-0x40];
  if(handler==SYSTEM_DUMMY||!handler){exception_return(c);return 1;}
  /* SHC volatile register frame, matching the documented callback ABI. */
  push(c,c->r[0]);push(c,c->r[1]);push(c,c->r[2]);push(c,c->r[3]);push(c,mask);
  push(c,c->r[4]);push(c,c->r[5]);push(c,c->r[6]);push(c,c->r[7]);push(c,c->pr);push(c,c->gbr);
  mask|=(uint32_t)(int32_t)(int16_t)priority;
  bus_w32(s,MASK_VALUE,mask);s->scu_reg[0xa0/4]=mask;
  c->sr=(priority>>16)&0x3f3u;c->pr=SYSTEM_RETURN;c->pc=handler;c->cycles+=12;return 1;
 }
 if(pc<ALPHA_SATURN_SYSTEM_BASE||pc>=ALPHA_SATURN_SYSTEM_BASE+512u)return stopped(c,"Unknown native system entry");
 unsigned id=(pc-ALPHA_SATURN_SYSTEM_BASE)/4u,slot=0x06000200u+id*4u;++p->calls[id];
 if(p->calls[id]==1)fprintf(stderr,"NATIVE_SYSTEM_CALL slot=%08x r4=%08x r5=%08x r6=%08x pr=%08x\n",slot,c->r[4],c->r[5],c->r[6],c->pr);
 if(slot==0x06000358u||(slot>=0x06000380u&&slot<=0x060003acu)){
  if(!alpha_saturn_native_save(c,slot&0xfffu))return stopped(c,"Unsupported native save operation");
  c->pc=c->pr;c->cycles+=4;return 1;
 }
 switch(slot){
 case 0x06000300u:
  if(c->is_slave||c->r[4]<0x40||c->r[4]>=0x60)return stopped(c,"Invalid SCU callback registration");
  p->handlers[c->r[4]-0x40]=c->r[5]?c->r[5]:SYSTEM_DUMMY;break;
 case 0x06000304u:
  if(c->r[4]<0x40||c->r[4]>=0x60)return stopped(c,"Invalid SCU callback query");
  c->r[0]=p->handlers[c->r[4]-0x40];break;
 case 0x06000310u:
  /* This title deliberately uses entry 0x94 (VBR+0x250) as the slave-entry
   * mailbox. Preserve the table-address operation, including that use. */
  if(c->r[4]>=256)return stopped(c,"Invalid interrupt vector");
  bus_w32(s,c->vbr+c->r[4]*4u,c->r[5]?c->r[5]:SYSTEM_IRQ+c->r[4]*4u);break;
 case 0x06000314u:c->r[0]=bus_r32(s,c->vbr+c->r[4]*4u);break;
 case 0x06000320u:{
  if(c->is_slave||c->r[4]>1)return stopped(c,"Invalid native display-clock request");
  uint16_t pal=s->vdp2_reg[0x04/2]&1u;vdp1_soft_reset(s);
  memset(s->vdp2_reg,0,sizeof(s->vdp2_reg));s->vdp2_reg[0x04/2]=pal;s->vdp2_reg[0]=(uint16_t)c->r[4];
  ++s->vdp2_vram_epoch;++s->cram_epoch;
  s->scu_ipend=0;scu_dsp_soft_reset(s);sound_clock_change_reset(s);
  s->slave_enabled=0;s->slave_started=0;s->clock_352=(int)c->r[4];
  s->scu_reg[0xa0/4]=bus_r32(s,MASK_VALUE);s->smpc_resd=0;
  bus_w32(s,0x06000324u,c->r[4]);break;
 }
 case 0x06000330u:{unsigned i=c->r[4]&255u;unsigned old=p->semaphores[i];p->semaphores[i]=(unsigned char)(old|128u);c->r[0]=(old==0);break;}
 case 0x06000334u:p->semaphores[c->r[4]&255u]=0;break;
 case 0x06000340u:case 0x06000344u:{
  uint32_t mask=slot==0x06000340u?c->r[4]:(bus_r32(s,MASK_VALUE)&c->r[4])|c->r[5];
  bus_w32(s,MASK_VALUE,mask);bus_w32(s,0x25fe00a0u,mask);
  uint32_t ack=slot==0x06000340u?mask:c->r[4]|c->r[5];bus_w32(s,0x25fe00a4u,ack);
  if(!(mask&0x10000u)){bus_w32(s,0x25fe00a4u,ack&0xffffu);bus_w32(s,0x25fe00a8u,0);}break;
 }
 case 0x06000280u:
  for(unsigned i=0;i<32;++i)p->priorities[i]=bus_r32(s,c->r[4]+i*4u);break;
 default:return stopped(c,"System service has not been implemented");
 }
 c->pc=c->pr;c->cycles+=4;return 1;
}
