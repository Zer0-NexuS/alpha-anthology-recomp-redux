/* Graphics-only before/after comparisons. No CPU is resumed from a fixture. */
#include "saturn.h"
#include "canvas_composite.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void alpha_before_alpha_saturn_canvas_composite(saturn *,uint32_t *,int,int,int,int,int,uint64_t);
int main(int argc,char **argv){
 if(argc<2)return 2;saturn *original=malloc(sizeof(*original)),*s=malloc(sizeof(*s));uint32_t *a=malloc(512*224*4),*b=malloc(512*224*4);if(!original||!s||!a||!b)return 2;
 unsigned cases=0;unsigned long long pixels=0;int ok=1;
 for(int i=1;ok&&i<argc;++i){
  FILE *f=fopen(argv[i],"rb");if(!f||fread(original,1,sizeof(*original),f)!=sizeof(*original))return 2;fclose(f);
  int sw,sh;vdp2_display_size(original,&sw,&sh);if(sw<1||sw>512||sh<1||sh>256)return 2;
  for(unsigned width=384;ok&&width<=512;width+=128)for(unsigned mode=0;ok&&mode<4;++mode)for(unsigned mutation=0;ok&&mutation<3;++mutation){
   memcpy(s,original,sizeof(*s));s->cur=NULL;s->vdp1_show_interp=0;s->vdp1_interp_ready=0;s->vdp2_reg[0x0e/2]=(uint16_t)((s->vdp2_reg[0x0e/2]&~0x3000u)|(mode<<12));
   if(mutation==1){for(unsigned n=0;n<CRAM_SIZE;n+=7)s->cram[n]^=(unsigned char)(n*13+71);++s->cram_epoch;}
   if(mutation==2){for(unsigned n=0;n<VDP2_VRAM_SZ;n+=37)s->vdp2_vram[n]^=(unsigned char)(n*3+17);++s->vdp2_vram_epoch;}
   uint64_t owner=UINT64_C(500000)+cases;int x=((int)width-sw)/2,y=(224-sh)/2;
   alpha_before_alpha_saturn_canvas_composite(s,a,width,224,0,x,y,owner);
   alpha_saturn_canvas_composite(s,b,width,224,0,x,y,owner);
   ++cases;pixels+=(unsigned long long)width*224;
   if(memcmp(a,b,width*224*4)){unsigned n=0;while(n<width*224&&a[n]==b[n])++n;fprintf(stderr,"Frame cache mismatch file=%s width=%u mode=%u mutation=%u pixel=%u values=%08x/%08x\n",argv[i],width,mode,mutation,n,a[n],b[n]);ok=0;}
  }
 }
 printf("{\"passed\":%s,\"fixtures\":%d,\"frame_cases\":%u,\"pixel_comparisons\":%llu,\"guest_execution\":false}\n",ok?"true":"false",argc-1,cases,pixels);
 free(original);free(s);free(a);free(b);return ok?0:1;
}
