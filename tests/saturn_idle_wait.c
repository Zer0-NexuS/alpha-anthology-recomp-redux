/* Paired execution of the actual five-instruction wait with folding off/on. */
#include "saturn.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern int alpha_sh2_idle_folding;
extern uint64_t alpha_sh2_compiled_instructions,alpha_sh2_folded_idle_instructions;
static unsigned checks;
static void check(int ok){++checks;if(!ok){fprintf(stderr,"Idle-wait check %u failed\n",checks);exit(1);}}
static void normalize(saturn *s){
 s->master.sys=s->slave.sys=NULL;s->master.if_page=s->slave.if_page=NULL;s->cur=NULL;
}
static void warm(sh2 *c,saturn *s,unsigned mode){
 if(mode<2)return;
 for(unsigned n=0;n<2;++n){
  uint32_t address=0x06010190u+n*16u;unsigned set=(address>>4)&63u,way=(mode&1)?3:1;
  c->cache_valid[set][way]=1;c->cache_tag[set][way]=(address>>10)&0x7ffffu;
  c->cache_lru[set]=(unsigned)(mode*13+n*7)&63u;
  memcpy(c->cache_data+(way<<10)+(set<<4),s->wram_h+(address-0x06000000u),16);
 }
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 saturn *base=calloc(1,sizeof(*base)),*one=malloc(sizeof(*one)),*two=malloc(sizeof(*two));check(base&&one&&two);
 saturn_init(base);FILE *f=fopen(argv[1],"rb");check(f!=NULL);
 check(fread(base->wram_h+0x8000,1,469000,f)>450000);fclose(f);
 unsigned folded_cases=0;uint64_t total_folded=0;
 for(unsigned test=0;test<512;++test){
  memcpy(one,base,sizeof(*one));int slave=test%11!=0;
  sh2 *c=slave?&one->slave:&one->master;
  uint32_t pc=0x06010198u+((test&1)?0x20000000u:0);
  sh2_reset(c,one,slave,pc,0x06007000u);c->r[12]=0xfffffe11;c->r[13]=0x80;
  c->r[3]=0xdead0000u+test;c->sr=0x000003f1u;c->cycles=test%7;c->run_target=test%9;
  const unsigned modes[]={0,1,3,9,11};c->onchip[0x92]=modes[test%5];
  c->onchip[0x11]=(test%7==0)?0x80:(unsigned char)(test&0x7f);
  warm(c,one,test%6);
  if(test%17==0)c->r[13]=0x40;
  if(test%19==0)c->r[12]=0xfffffe13;
  if(test%23==0)one->trace_enabled=1;
  else one->trace_enabled=0;
  if(test%29==0){one->rrange_lo=0x06010198;one->rrange_hi=0x060101a1;}
  if(test%97==0)one->wram_h[0x1019a]^=1; /* unknown neighboring code must still stop normally */
  if(test%101==0 && (c->onchip[0x92]&1u)){
   unsigned set=(0x06010190u>>4)&63u;
   for(unsigned way=0;way<4;++way)if(c->cache_valid[set][way])c->cache_data[(way<<10)+(set<<4)+10]^=1;
  }
  memcpy(two,one,sizeof(*two));sh2 *d=slave?&two->slave:&two->master;d->sys=two;
  unsigned budget=(test*37)%513;
  alpha_sh2_idle_folding=0;alpha_sh2_compiled_instructions=0;alpha_sh2_folded_idle_instructions=0;
  uint64_t retired_one=sh2_run(c,budget),instructions=alpha_sh2_compiled_instructions;
  alpha_sh2_idle_folding=1;alpha_sh2_compiled_instructions=0;
  uint64_t retired_two=sh2_run(d,budget),folded=alpha_sh2_folded_idle_instructions;
  if(folded){++folded_cases;total_folded+=folded;}
  check(retired_one==retired_two);check(instructions==alpha_sh2_compiled_instructions);
  if(test%41==0 && slave && !c->halted && !d->halted){
   frt_capture(c);frt_capture(d);
   alpha_sh2_idle_folding=0;alpha_sh2_compiled_instructions=0;retired_one=sh2_run(c,48);instructions=alpha_sh2_compiled_instructions;
   alpha_sh2_idle_folding=1;alpha_sh2_compiled_instructions=0;retired_two=sh2_run(d,48);
   check(retired_one==retired_two && instructions==alpha_sh2_compiled_instructions);
   check(!(c->onchip[0x11]&0x80u) && !(d->onchip[0x11]&0x80u));
  }
  check(c->if_tag==d->if_tag);check((c->if_page!=NULL)==(d->if_page!=NULL));
  if(c->if_page)check(c->if_page-(const uint8_t *)one==d->if_page-(const uint8_t *)two);
  normalize(one);normalize(two);check(!memcmp(one,two,sizeof(*one)));
 }
 check(folded_cases>100 && total_folded>10000);
 printf("{\"passed\":true,\"checks\":%u,\"cases\":512,\"folded_cases\":%u,\"folded_instructions\":%llu,\"whole_machine_and_cache_equal\":true,\"retired_counts_equal\":true}\n",checks,folded_cases,(unsigned long long)total_folded);
 free(base);free(one);free(two);return 0;
}
