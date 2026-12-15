/* Original versus private compositor and context-cache isolation, no CPUs. */
#include "saturn.h"
#include "canvas_composite.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv){
 if(argc!=2)return 2;
 saturn *a=malloc(sizeof(*a)),*b=malloc(sizeof(*b));FILE *f=fopen(argv[1],"rb");
 if(!a||!b||!f||fread(a,1,sizeof(*a),f)!=sizeof(*a))return 2;
 fclose(f);memcpy(b,a,sizeof(*b));
 if(!(a->vdp2_reg[0]&0x8000u))return 2;
 int w,h;vdp2_display_size(a,&w,&h);if(w<1||w>704||h<1||h>512)return 2;
 size_t bytes=(size_t)w*h*sizeof(uint32_t);
 uint32_t *original=malloc(bytes),*copy=malloc(bytes),*changed=malloc(bytes),*again=malloc(bytes);
 if(!original||!copy||!changed||!again)return 2;
 vdp2_render(a,original,w,h,0);alpha_saturn_canvas_composite(a,copy,w,h,0,0,0,1);
 if(memcmp(original,copy,bytes)){fprintf(stderr,"Identity compositor differs\n");return 1;}
 /* Isolate the cached-background path without blending or windows. These
  * changes affect only test copies, after the actual source-frame check. */
 a->vdp2_reg[0xec/2]=0;
 for(unsigned n=0xd0/2;n<=0xd6/2;++n)a->vdp2_reg[n]=0;
 memcpy(b,a,sizeof(*b));vdp2_render(a,original,w,h,0);
 alpha_saturn_canvas_composite(a,copy,w,h,0,0,0,1);
 if(memcmp(original,copy,bytes)){fprintf(stderr,"Unblended compositor differs\n");return 1;}
 for(unsigned n=0;n<sizeof(b->cram);++n)b->cram[n]^=0x1f;
 vdp2_render(b,changed,w,h,1);alpha_saturn_canvas_composite(b,copy,w,h,0,0,0,2);
 if(memcmp(changed,copy,bytes)){fprintf(stderr,"Second compositor context differs\n");return 1;}
 alpha_saturn_canvas_composite(a,again,w,h,0,0,0,1);
 if(memcmp(original,again,bytes)){fprintf(stderr,"First compositor context reused second palette\n");return 1;}
 unsigned sensitive=0;for(int n=0;n<w*h;++n)sensitive+=original[n]!=changed[n];
 printf("{\"passed\":true,\"width\":%d,\"height\":%d,\"compared_bytes\":%zu,\"changed_palette_pixels\":%u}\n",w,h,bytes*3,sensitive);
 free(original);free(copy);free(changed);free(again);free(a);free(b);return 0;
}
