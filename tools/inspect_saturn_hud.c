/* Graphics-only inspection of a captured frame. No saved-machine resume or
 * CPU instruction execution: rewalk only its bounded VDP1 command list. */
#include "saturn.h"
#include "vulkan_renderer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static saturn *machine;
static unsigned word(const unsigned char *p){return (unsigned)p[0]<<8|p[1];}
static int packet(const unsigned char *a,const unsigned char *b){return !memcmp(a,b,2)&&!memcmp(a+4,b+4,28);}
static int inspect(void *unused,const saturn_vk_vdp1_op *op){
 (void)unused;if(op->kind!=SATURN_VK_VDP1_QUAD)return 1;
 if(!((op->tw==288&&op->th==24)||(op->tw==192&&op->th==22)||(op->tw==48&&op->th==21)))return 1;
 unsigned addr=machine->vdp1_copr&(VDP1_VRAM_SZ-1u);int source=-1;
 for(unsigned n=0;n<256;++n)if(packet(machine->vdp1_vram+addr,machine->wram_h+0x69500+n*32)){source=(int)n;break;}
 printf("{\"chr\":%u,\"tw\":%u,\"th\":%u,\"colr\":%u,\"pmod\":%u,\"flip\":%u,\"vram_command\":%u,\"source_packet_index\":%d,\"xy\":[",op->chr,op->tw,op->th,op->colr,op->pmod,op->flip,addr,source);
 for(unsigned n=0;n<8;++n){printf("%s%d",n?",":"",op->xy[n]);}
 puts("]}");return 1;
}
int main(int argc,char **argv){
 if(argc!=3)return 2;
 FILE *input=fopen(argv[1],"rb");machine=malloc(sizeof(*machine));
 if(!input||!machine||fread(machine,1,sizeof(*machine),input)!=sizeof(*machine))return 2;
 fclose(input);
 for(unsigned n=4;n<8;++n){
  const unsigned char *d=machine->wram_h+0x7bc28+n*24;
  printf("{\"health_descriptor\":%u,\"words\":[",n);
  for(unsigned at=0;at<24;at+=2){printf("%s%u",at?",":"",word(d+at));}
  puts("]}");
 }
 FILE *vram=fopen(argv[2],"wb");if(!vram)return 2;
 if(fwrite(machine->vdp1_vram,1,sizeof(machine->vdp1_vram),vram)!=sizeof(machine->vdp1_vram)||fclose(vram))return 2;
 machine->cur=NULL;saturn_vdp1_gpu_sink sink={NULL,inspect,NULL};vdp1_gpu_bind(machine,&sink);vdp1_execute(machine);vdp1_gpu_bind(machine,NULL);
 free(machine);return 0;
}
