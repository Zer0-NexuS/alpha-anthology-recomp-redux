#include "native_save.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
uint8_t bus_r8(saturn *s,uint32_t a){assert(a>=0x06000000u&&a<0x06100000u);return s->wram_h[a-0x06000000u];}
uint16_t bus_r16(saturn *s,uint32_t a){return bus_r8(s,a)<<8|bus_r8(s,a+1);}
uint32_t bus_r32(saturn *s,uint32_t a){return (uint32_t)bus_r16(s,a)<<16|bus_r16(s,a+2);}
void bus_w8(saturn *s,uint32_t a,uint8_t n){assert(a>=0x06000000u&&a<0x06100000u);s->wram_h[a-0x06000000u]=n;}
void bus_w16(saturn *s,uint32_t a,uint16_t n){bus_w8(s,a,n>>8);bus_w8(s,a+1,n);}
void bus_w32(saturn *s,uint32_t a,uint32_t n){bus_w16(s,a,n>>16);bus_w16(s,a+2,n);}
static void check(int value){++checks;if(!value){fprintf(stderr,"Save check %u failed\n",checks);exit(1);}}
static unsigned call(sh2 *c,unsigned op,unsigned a,unsigned b,unsigned d,unsigned e){c->r[4]=a;c->r[5]=b;c->r[6]=d;c->r[7]=e;c->r[0]=0xdeadbeefu;check(alpha_saturn_native_save(c,op));return c->r[0];}
int main(void){
 saturn *s=calloc(1,sizeof(*s));check(s!=NULL);sh2 c={0};c.sys=s;
 unsigned dir=0x06010000u,data=0x06020000u,out=0x06030000u,stat=0x06040000u;
 call(&c,0x358,0x06080000u,0x06090000u,0x060a0000u,0);
 check(bus_r32(s,0x06000354u)==0x06090000u);check(bus_r32(s,0x060a0000u)==0x00010001u);
 check(call(&c,0x38c,0,1,stat,0)==2);check(call(&c,0x388,0,0,0,0)==0);
 check(call(&c,0x384,0,0,0,0)==0);check(call(&c,0x384,1,0,0,0)==1);
 check(call(&c,0x38c,0,1,stat,0)==0);check(bus_r32(s,stat)==32768);check(bus_r32(s,stat+16)==510);
 const unsigned sizes[]={0,1,28,29,86,87,800,13000,29000};
 for(unsigned trial=0;trial<sizeof(sizes)/sizeof(sizes[0]);++trial){
  unsigned n=sizes[trial];memset(s->wram_h+0x10000,0,36);memcpy(s->wram_h+0x10000,"ZERO3_SAVE1",11);
  memcpy(s->wram_h+0x1000c,"TEST SAVE",9);bus_w32(s,dir+28,n);bus_w32(s,dir+24,1234567);
  for(unsigned i=0;i<n;++i)bus_w8(s,data+i,(unsigned char)(i*31u+trial));
  check(call(&c,0x390,0,dir,data,0)==0);
  memset(s->wram_h+0x30000,0xa5,30000);check(call(&c,0x394,0,dir,out,0)==0);
  check(!memcmp(s->wram_h+0x20000,s->wram_h+0x30000,n));check(bus_r8(s,out+n)==0xa5);
  check(call(&c,0x3a0,0,dir,data,0)==0);
  if(n){s->wram_h[0x20000]^=1;check(call(&c,0x3a0,0,dir,data,0)==7);s->wram_h[0x20000]^=1;}
  check(call(&c,0x390,0,dir,data,1)==6);
  check(call(&c,0x39c,0,dir,1,stat)==1);check(bus_r32(s,stat+28)==n);check(bus_r32(s,stat+24)==1234567);
  check(call(&c,0x39c,0,dir,0,stat)==0xffffffffu);
 }
 unsigned char *before=malloc(BUP_SIZE);check(before!=NULL);memcpy(before,s->bup,BUP_SIZE);
 bus_w32(s,dir+28,32769);check(call(&c,0x390,0,dir,data,0)==4);check(!memcmp(before,s->bup,BUP_SIZE));
 check(call(&c,0x398,0,dir,0,0)==0);check(call(&c,0x394,0,dir,out,0)==5);check(call(&c,0x38c,0,1,stat,0)==0);check(bus_r32(s,stat+16)==510);
 for(unsigned y=0;y<128;y+=7)for(unsigned m=1;m<=12;++m){
  unsigned values[]={y,m,15,13,47,0};for(unsigned i=0;i<6;++i)bus_w8(s,dir+i,values[i]);
  unsigned date=call(&c,0x3a8,dir,0,0,0);call(&c,0x3a4,date,stat,0,0);
  for(unsigned i=0;i<5;++i)check(bus_r8(s,stat+i)==values[i]);check(bus_r8(s,stat+5)<7);
 }
 free(before);free(s);printf("{\"passed\":true,\"checks\":%u,\"firmware_used\":false,\"large_chain_round_trip\":true}\n",checks);return 0;
}
