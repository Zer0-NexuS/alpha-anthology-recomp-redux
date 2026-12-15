/* Test whether one diagnostic fixture's completed command list can reproduce
 * its visible layer. This never runs a CPU or creates an execution save state. */
#include "saturn.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv){
 if(argc!=3)return 2;
 saturn *s=malloc(sizeof(*s));FILE *f=fopen(argv[1],"rb");
 if(!s||!f||fread(s,1,sizeof(*s),f)!=sizeof(*s))return 2;
 fclose(f);
 int w,h;vdp2_display_size(s,&w,&h);if(w<1||w>704||h<1||h>512)return 2;
 size_t bytes=(size_t)w*h*4;uint32_t *original=malloc(bytes),*replay=malloc(bytes);if(!original||!replay)return 2;
 vdp2_render(s,original,w,h,0);
 unsigned target=s->fb_draw^1;s->fb_draw=target;
 memset(s->vdp1_fb[target],0,VDP1_FB_SZ);memset(s->vdp1_meshfb[target],0,VDP1_FB_SZ);
 vdp1_execute(s);s->fb_draw^=1;
 vdp2_render(s,replay,w,h,0);unsigned differences=0;
 for(int n=0;n<w*h;++n)differences+=original[n]!=replay[n];
 int result=png_write(argv[2],replay,w,h);
 printf("{\"width\":%d,\"height\":%d,\"different_pixels\":%u,\"exact\":%s}\n",w,h,differences,differences?"false":"true");
 free(original);free(replay);free(s);return result?1:0;
}
