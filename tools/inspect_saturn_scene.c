/* Graphics-only layer isolation from a captured retail frame. This utility
 * never resumes its machine, executes a CPU instruction or advances clocks. */
#include "saturn.h"
#include "canvas_composite.h"
#include "vulkan_renderer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static saturn *machine;
void alpha_saturn_inspect_cells(saturn *);
static int inspect(void *unused,const saturn_vk_vdp1_op *op){
 (void)unused;
 if(op->kind!=SATURN_VK_VDP1_QUAD)return 1;
 int lo=op->xy[0],hi=lo,top=op->xy[1],bottom=top;
 for(unsigned n=2;n<8;n+=2){if(op->xy[n]<lo)lo=op->xy[n];if(op->xy[n]>hi)hi=op->xy[n];if(op->xy[n+1]<top)top=op->xy[n+1];if(op->xy[n+1]>bottom)bottom=op->xy[n+1];}
 if(lo>0||top>80||bottom<40)return 1;
 printf("SPRITE {\"command\":%u,\"chr\":%u,\"texture\":[%u,%u],\"box\":[%d,%d,%d,%d],\"pmod\":%u,\"textured\":%d}\n",machine->vdp1_copr,op->chr,op->tw,op->th,lo,top,hi,bottom,op->pmod,op->textured);
 return 1;
}
int main(int argc,char **argv){
 if(argc!=3)return 2;
 FILE *input=fopen(argv[1],"rb");saturn *original=malloc(sizeof(*original));machine=malloc(sizeof(*machine));uint32_t *pixels=malloc(512u*224u*4u);
 if(!input||!original||!machine||!pixels||fread(original,1,sizeof(*original),input)!=sizeof(*original))return 2;
 fclose(input);int sw,sh;vdp2_display_size(original,&sw,&sh);
 char vram_path[1024];snprintf(vram_path,sizeof(vram_path),"%s.vdp2.bin",argv[2]);FILE *vram=fopen(vram_path,"wb");
 if(!vram||fwrite(original->vdp2_vram,1,sizeof(original->vdp2_vram),vram)!=sizeof(original->vdp2_vram)||fclose(vram))return 2;
 alpha_saturn_inspect_cells(original);
 printf("REGISTERS {\"source\":[%d,%d],\"bgon\":%u,\"windows\":[%u,%u,%u,%u]}\n",sw,sh,original->vdp2_reg[0x20/2],original->vdp2_reg[0xd0/2],original->vdp2_reg[0xd2/2],original->vdp2_reg[0xd4/2],original->vdp2_reg[0xd6/2]);
 for(unsigned mode=0;mode<6;++mode){
  memcpy(machine,original,sizeof(*machine));machine->cur=NULL;memset(machine->vdp1_fb,0,sizeof(machine->vdp1_fb));memset(machine->vdp1_meshfb,0,sizeof(machine->vdp1_meshfb));machine->vdp1_show_interp=0;machine->vdp1_interp_ready=0;
  if(mode)machine->vdp2_reg[0x20/2]&=~(31u^(1u<<(mode-1)));
  alpha_saturn_canvas_composite(machine,pixels,512,224,0,(512-sw)/2,(224-sh)/2,UINT64_C(9000)+mode);
  char path[1024];snprintf(path,sizeof(path),"%s-layer-%u.png",argv[2],mode);if(png_write(path,pixels,512,224))return 2;
  printf("LAYER {\"mode\":%u,\"left_black_rows\":[",mode);
  for(unsigned x=0;x<12;++x){unsigned black=0;for(unsigned y=40;y<196;++y)if(!(pixels[y*512+x]&0xffffffu))++black;printf("%s%u",x?",":"",black);}puts("]}");
 }
 memcpy(machine,original,sizeof(*machine));machine->cur=NULL;saturn_vdp1_gpu_sink sink={NULL,inspect,NULL};vdp1_gpu_bind(machine,&sink);vdp1_execute(machine);vdp1_gpu_bind(machine,NULL);
 free(original);free(machine);free(pixels);return 0;
}
