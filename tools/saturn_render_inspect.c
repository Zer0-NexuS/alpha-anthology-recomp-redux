/* Read-only VDP register/command inspection of a render diagnostic fixture. */
#include "saturn.h"
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include "sh2_isa.h"
static unsigned word(const unsigned char *p,unsigned a){return p[a]<<8|p[a+1];}
static int coordinate(unsigned value){return (short)(value<<3)>>3;}
int main(int argc,char **argv){
 if(argc!=2 && argc!=4)return 2;
 saturn *s=malloc(sizeof(*s));FILE *f=fopen(argv[1],"rb");
 if(!s||!f||fread(s,1,sizeof(*s),f)!=sizeof(*s))return 2;
 fclose(f);
 printf("LAYOUT wram_h=%zu wram_l=%zu bios=%zu dram4=%zu\n",offsetof(saturn,wram_h),offsetof(saturn,wram_l),offsetof(saturn,bios),offsetof(saturn,alpha_dram4));
 printf("clock=%llu field=%llu fb_draw=%d local=%d,%d\n",(unsigned long long)s->clk,(unsigned long long)s->frames,s->fb_draw,s->vdp1_local_x,s->vdp1_local_y);
 if(argc==4){
  unsigned pc=(unsigned)strtoul(argv[2],NULL,16),count=(unsigned)strtoul(argv[3],NULL,0);
  if((pc&1) || count>4096){free(s);return 2;}
  for(unsigned n=0;n<count;++n,pc+=2){
   unsigned a=pc&0x07ffffffu;const unsigned char *p=NULL;
   if(a<0x100000u)p=s->bios+(a&0x7ffffu);
   else if(a>=0x06000000u && a<0x06100000u)p=s->wram_h+(a&0xfffffu);
   else if(a>=0x00200000u && a<0x00300000u)p=s->wram_l+(a&0xfffffu);
   else if(a>=0x02400000u && a<0x02800000u)p=s->alpha_dram4+(a-0x02400000u);
   if(!p){free(s);return 2;}
   char text[128];unsigned op=(unsigned)p[0]<<8|p[1];
   if(!sh2_format((uint16_t)op,pc,text))snprintf(text,sizeof(text),".word %04x",op);
   printf("ASM %08x %04x %s\n",pc,op,text);
  }
  free(s);return 0;
 }
 for(unsigned a=0;a<0x110;a+=2)printf("VDP2 %03x %04x\n",a,s->vdp2_reg[a/2]);
 unsigned address=0,ret=~0u;
 for(unsigned n=0;n<8192 && address<VDP1_VRAM_SZ-32;++n){
  const unsigned char *v=s->vdp1_vram;unsigned ctrl=word(v,address),link=word(v,address+2),jump=ctrl>>12&7;
  if(ctrl&0x8000)break;
  printf("CMD %05x ctrl=%04x pmod=%04x colr=%04x source=%05x texture=%ux%u xy=",address,ctrl,word(v,address+4),word(v,address+6),word(v,address+8)*8u,(word(v,address+10)>>8&63)*8u,word(v,address+10)&255);
  for(unsigned k=0;k<8;++k)printf("%s%d",k?",":"",coordinate(word(v,address+12+k*2)));
  puts("");
  switch(jump&3){case 0:address+=32;break;case 1:address=link*8u;break;case 2:if(ret==~0u)ret=address+32;address=link*8u;break;default:if(ret!=~0u){address=ret;ret=~0u;}else address+=32;}
 }
 free(s);return 0;
}
