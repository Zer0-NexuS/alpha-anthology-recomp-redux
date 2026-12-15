/* Public synthetic relocation cases, compared with the original SH-2 core. */
#include "saturn.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static saturn s;
static unsigned checks;
static void check(int ok,const char *why){++checks;if(!ok){fprintf(stderr,"FAIL %s\n",why);exit(2);}}
static void put(FILE *out,const void *p,size_t n){check(fwrite(p,1,n,out)==n,"write exact state");}
int main(int argc,char **argv){
 if(argc!=2)return 1;FILE *out=fopen(argv[1],"wb");if(!out)return 1;
 const uint16_t words[]={0xe345,0x7331,0x312c,0x920a,0xd107,0xc708,
  0xa001,0xb001,0x8901,0x8b01,0x8d01,0x8f01,0x400b,0x402b,
  0x0023,0x0003,0x000b,0x002b,0x4e0e,0x2ab2,0x6ba2,0x0009};
 const uint32_t bases[]={0x06004000,0x06014000,0x06024002};
 saturn_init(&s);
 for(unsigned place=0;place<3;++place)for(unsigned alias=0;alias<2;++alias)
 for(unsigned n=0;n<sizeof(words)/sizeof(words[0]);++n)for(unsigned t=0;t<2;++t){
  uint32_t physical=bases[place]+n*64,pc=physical|(alias?0x20000000:0);
  sh2 *c=&s.master;sh2_reset(c,&s,0,pc,0x060ff000);
  for(unsigned reg=0;reg<16;++reg)c->r[reg]=0x300+reg*4;
  c->r[0]=0x06070000;c->r[1]=5;c->r[2]=9;c->r[10]=0x06080000;
  c->r[11]=0xdeadbeef;c->r[14]=t?0x21:0x20;c->r[15]=0x060ff000;
  c->sr=t;c->pr=0x06071000;c->cycles=100;
  bus_w16(&s,physical,words[n]);bus_w16(&s,physical+2,0x7004);
  bus_w16(&s,physical+24,0xff93);
  bus_w32(&s,((physical+4)&~3u)+28,0x8badf00d);
  bus_w32(&s,0x06080000,0x12345678);
  bus_w32(&s,0x060ff000,0x06072000);bus_w32(&s,0x060ff004,0x21);
  if(!alias)bus_w8(&s,0xfffffe92,1);
  int retired=sh2_step(c);check(retired>0 && !c->fault,"relocated instruction executes");
  uint32_t state[30];memcpy(state,c->r,sizeof(c->r));
  state[16]=c->pc;state[17]=c->pr;state[18]=c->sr;state[19]=c->gbr;state[20]=c->vbr;
  state[21]=c->mach;state[22]=c->macl;state[23]=c->sleeping;state[24]=c->halted;
  state[25]=c->cycles;state[26]=c->cycles>>32;state[27]=s.irq_depth;
  state[28]=retired;state[29]=n;
  put(out,state,sizeof(state));put(out,c->onchip,sizeof(c->onchip));
  put(out,c->cache_data,sizeof(c->cache_data));put(out,c->cache_tag,sizeof(c->cache_tag));
  put(out,c->cache_valid,sizeof(c->cache_valid));put(out,c->cache_lru,sizeof(c->cache_lru));
 }
 put(out,s.wram_h,sizeof(s.wram_h));check(fclose(out)==0,"close state");
#ifdef ALPHA_NATIVE_SH2
 sh2_reset(&s.master,&s,0,0x0603f000,0x060ff000);bus_w16(&s,0x0603f000,0x0009);
 check(sh2_step(&s.master)==0 && s.master.halted && s.master.fault_pc==0x0603f000,
       "known instruction at unregistered PC still stops");
#endif
 printf("{\"checks\":%u,\"snapshots\":264,\"passed\":true}\n",checks);return 0;
}
