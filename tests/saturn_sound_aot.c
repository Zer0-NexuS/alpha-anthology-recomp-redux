/* Separate-executable native/reference sound instruction verification. */
#include "m68k.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t ram[0x4000];static unsigned checks,snapshots;
static void check(int ok){++checks;if(!ok){fprintf(stderr,"Sound check %u failed\n",checks);exit(1);}}
uint8_t m68k_r8(m68k *m,uint32_t a){(void)m;return ram[a&0x3fff];}
uint16_t m68k_r16(m68k *m,uint32_t a){a&=~1u;return (m68k_r8(m,a)<<8)|m68k_r8(m,a+1);}
uint32_t m68k_r32(m68k *m,uint32_t a){return ((uint32_t)m68k_r16(m,a)<<16)|m68k_r16(m,a+2);}
void m68k_w8(m68k *m,uint32_t a,uint8_t v){(void)m;ram[a&0x3fff]=v;}
void m68k_w16(m68k *m,uint32_t a,uint16_t v){a&=~1u;m68k_w8(m,a,v>>8);m68k_w8(m,a+1,v);}
void m68k_w32(m68k *m,uint32_t a,uint32_t v){m68k_w16(m,a,v>>16);m68k_w16(m,a+2,v);}
static void snapshot(FILE *out,m68k *m){
 uint32_t cpu[28];memcpy(cpu,m->d,sizeof(m->d));memcpy(cpu+8,m->a,sizeof(m->a));
 cpu[16]=m->pc;cpu[17]=m->usp;cpu[18]=m->ssp;cpu[19]=m->sr;
 cpu[20]=m->stopped;cpu[21]=m->halted;cpu[22]=m->in_exception;cpu[23]=m->stepping;
 cpu[24]=m->cycles;cpu[25]=m->cycles>>32;cpu[26]=m->irq_level;cpu[27]=m->irq_vector;
 check(fwrite(cpu,1,sizeof(cpu),out)==sizeof(cpu));check(fwrite(ram,1,sizeof(ram),out)==sizeof(ram));++snapshots;
}
int main(int argc,char **argv){
 if(argc!=3)return 2;FILE *in=fopen(argv[1],"rb");check(in!=NULL);check(fread(ram,1,sizeof(ram),in)==sizeof(ram));fclose(in);
 FILE *out=fopen(argv[2],"wb");check(out!=NULL);m68k m;m68k_reset(&m,NULL);
 unsigned retired=0;
 while(!m.stopped && !m.halted && retired<50){m68k_run(&m,1);snapshot(out,&m);++retired;}
 check(m.stopped && !m.halted);check(m.d[0]==7);check(m.d[1]==0);check(m.d[2]==0x12345678);
 check(m.d[3]==0xff55);check(m.a[0]==0x405);check(m.a[7]==0x800);check(m68k_r32(&m,0x400)==0x12345678);check(ram[0x404]==1);
 uint32_t return_pc=m.pc;m68k_set_irq(&m,3,-1);m68k_run(&m,1);snapshot(out,&m);
 check(!m.stopped && m.pc==0x1a0 && m.a[7]==0x7fa);
 m68k_run(&m,1);snapshot(out,&m);check(m.d[3]==0xff56);
 m68k_run(&m,1);snapshot(out,&m);check(m.pc==return_pc && m.a[7]==0x800);
 m68k_run(&m,1);snapshot(out,&m);check(m.pc==return_pc);check(!m.halted);
 m.pc=0x1aee;m.stopped=0;m68k_set_irq(&m,0,-1);
 m68k_run(&m,1);snapshot(out,&m);check(m.pc==0x22e6 && !m.halted);
 fclose(out);
#ifdef ALPHA_NATIVE_SOUND
 m.pc=0x180;m68k_w16(&m,0x180,0x7008);m68k_run(&m,1);check(m.halted);
#endif
 printf("{\"checks\":%u,\"snapshots\":%u,\"passed\":true}\n",checks,snapshots);return 0;
}
