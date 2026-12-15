/* Execute the original four compiled instructions and compare the complete
 * machine with their bounded, scheduler-local native wait fold. */
#include "saturn.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern int alpha_sh2_idle_folding;
extern uint64_t alpha_sh2_compiled_instructions,alpha_sh2_folded_idle_instructions;
static unsigned checks;
static void check(int ok,unsigned test){++checks;if(!ok){fprintf(stderr,"Main wait check %u failed, case %u\n",checks,test);exit(1);}}
static void normalize(saturn *s){s->master.sys=s->slave.sys=NULL;s->master.if_page=s->slave.if_page=NULL;s->cur=NULL;}
static void warm(sh2 *c,saturn *s,unsigned test){
 if(test%3==0)return;
 uint32_t address=0x0600f510u;unsigned set=(address>>4)&63u,way=test%4;
 c->cache_valid[set][way]=1;c->cache_tag[set][way]=(address>>10)&0x7ffffu;c->cache_lru[set]=test%64;
 memcpy(c->cache_data+(way<<10)+(set<<4),s->wram_h+(address-0x06000000u),16);
 if(test%101==0)c->cache_data[(way<<10)+(set<<4)+4]^=1;
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 saturn *base=calloc(1,sizeof(*base)),*one=malloc(sizeof(*one)),*two=malloc(sizeof(*two));check(base&&one&&two,0);
 saturn_init(base);FILE *f=fopen(argv[1],"rb");check(f!=NULL,0);check(fread(base->wram_h+0x8000,1,469000,f)>450000,0);fclose(f);
 unsigned folded_cases=0;uint64_t folded_instructions=0;
 for(unsigned test=0;test<768;++test){
  memcpy(one,base,sizeof(*one));int slave=test%13==0;sh2 *c=slave?&one->slave:&one->master;
  uint32_t pc=0x0600f512u+((test&1)?0x20000000u:0);sh2_reset(c,one,slave,pc,0x06007000u);
  c->r[0]=0xaacc0000u+test;c->r[3]=0xdead0000u+test;c->sr=(test%16)<<4|(test&1);c->cycles=test%7;c->run_target=test%9;
  const unsigned modes[]={0,1,3,9,11};c->onchip[0x92]=modes[test%5];
  one->wram_h[0x65f96]=one->wram_h[0x65f97]=0;
  if(test%7==0)one->wram_h[0x65f97]=1;
  if(test%11==0)one->wram_h[0x65f96]=0x80;
  if(test%17==0)one->wram_h[0xf5a3]^=0x10;
  if(test%23==0)one->trace_enabled=1;else one->trace_enabled=0;
  if(test%29==0){one->rrange_lo=0x0600f500;one->rrange_hi=0x06070000;}
  if(test%31==0){one->wrange_lo=0x0600f500;one->wrange_hi=0x06070000;}
  if(test%97==0)one->wram_h[0xf514]^=1;
  warm(c,one,test);
  memcpy(two,one,sizeof(*two));sh2 *d=slave?&two->slave:&two->master;d->sys=two;
  unsigned budget=(test*41)%1025;
  alpha_sh2_idle_folding=0;alpha_sh2_compiled_instructions=0;alpha_sh2_folded_idle_instructions=0;
  uint64_t retired=sh2_run(c,budget),instructions=alpha_sh2_compiled_instructions;
  alpha_sh2_idle_folding=1;alpha_sh2_compiled_instructions=0;
  uint64_t other=sh2_run(d,budget),folded=alpha_sh2_folded_idle_instructions;
  if(folded){++folded_cases;folded_instructions+=folded;}
  check(retired==other,test);check(instructions==alpha_sh2_compiled_instructions,test);
  if(test%37==0&&!c->halted&&!d->halted){
   one->wram_h[0x65f97]=two->wram_h[0x65f97]=1;
   alpha_sh2_idle_folding=0;alpha_sh2_compiled_instructions=0;retired=sh2_run(c,12);instructions=alpha_sh2_compiled_instructions;
   alpha_sh2_idle_folding=1;alpha_sh2_compiled_instructions=0;other=sh2_run(d,12);
   check(retired==other&&instructions==alpha_sh2_compiled_instructions,test);
  }
  check(c->if_tag==d->if_tag,test);check((c->if_page!=NULL)==(d->if_page!=NULL),test);
  if(c->if_page)check(c->if_page-(const uint8_t*)one==d->if_page-(const uint8_t*)two,test);
  normalize(one);normalize(two);check(!memcmp(one,two,sizeof(*one)),test);
 }
 check(folded_cases>300&&folded_instructions>50000,768);
 printf("{\"passed\":true,\"checks\":%u,\"cases\":768,\"folded_cases\":%u,\"folded_instructions\":%llu,\"whole_machine_and_cache_equal\":true,\"clock_and_retired_counts_equal\":true,\"wake_at_scheduler_boundary_verified\":true}\n",checks,folded_cases,(unsigned long long)folded_instructions);
 free(base);free(one);free(two);return 0;
}
