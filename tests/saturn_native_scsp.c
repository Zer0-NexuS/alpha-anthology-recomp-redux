/* Developer-only replay of original sound-register inputs, no guest resume. */
#include "saturn.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void m68k_set_irq(m68k *m,int level,int vector){(void)m;(void)level;(void)vector;}
int main(int argc,char **argv){
 if(argc!=3)return 2;FILE *in=fopen(argv[1],"rb");if(!in)return 2;
 char magic[8];uint16_t regs[2048];saturn *s=calloc(1,sizeof(*s));if(!s)return 2;
 if(fread(magic,1,8,in)!=8||memcmp(magic,"ASCSP001",8)||fread(regs,1,sizeof(regs),in)!=sizeof(regs)||fread(s->sound_ram,1,SOUND_RAM_SZ,in)!=SOUND_RAM_SZ)return 2;
 fclose(in);scsp_reset(s);
 for(unsigned a=0;a<0x1000;a+=2){uint16_t value=regs[a/2];if(a<0x400&&(a%0x20)==0)value&=~0x1000;scsp_write(s,a,value);}
 scsp_write(s,14*0x20,regs[14*16]|0x1000);
 FILE *out=fopen(argv[2],"wb");if(!out)return 2;
 for(unsigned n=0;n<44100;++n){int16_t lr[2];scsp_render(s,lr,lr+1);if(fwrite(lr,1,4,out)!=4)return 2;
  if(n%4410==0)for(unsigned i=14;i<=15;++i)printf("NATIVE_SLOT sample=%u slot=%u env=%u phase=%u addr=%u\n",n,i,s->scsp_slot[i].env,s->scsp_slot[i].phase,s->scsp_slot[i].pos);
 }
 fclose(out);free(s);return 0;
}
