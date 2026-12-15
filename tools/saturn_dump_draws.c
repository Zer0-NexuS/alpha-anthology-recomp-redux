/* Read-only graphics capture inspection. No CPU or scheduler is resumed. */
#include "saturn.h"
#include "vulkan_renderer.h"
#include <stdio.h>
#include <stdlib.h>
static int inspect(void *data,const saturn_vk_vdp1_op *op){
 const saturn *s=data;
 printf("{\"packet\":%u,\"kind\":%u,\"textured\":%d,\"chr\":%u,\"size\":[%u,%u],\"colr\":%u,\"pmod\":%u,\"flip\":%u,\"xy\":[",s->vdp1_copr,op->kind,op->textured,op->chr,op->tw,op->th,op->colr,op->pmod,op->flip);
 for(unsigned n=0;n<8;++n)printf("%s%d",n?",":"",op->xy[n]);puts("]}");return 1;
}
int main(int argc,char **argv){
 if(argc!=2)return 2;FILE *in=fopen(argv[1],"rb");saturn *s=malloc(sizeof(*s));if(!in||!s||fread(s,1,sizeof(*s),in)!=sizeof(*s))return 2;fclose(in);s->cur=NULL;saturn_vdp1_gpu_sink sink={s,inspect,NULL};vdp1_gpu_bind(s,&sink);vdp1_execute(s);vdp1_gpu_bind(s,NULL);free(s);return 0;
}
