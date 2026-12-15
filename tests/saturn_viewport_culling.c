/* Test the compiled retail comparison sites against independent pixel bounds. */
#include "saturn.h"
#include "viewport.h"
#include "sh2_native_registry.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
static void check(int ok,const char *why){++checks;if(!ok){fprintf(stderr,"Viewport check %u: %s\n",checks,why);exit(1);}}
typedef struct {uint32_t pc;unsigned n,m,right;} site;
static const site sites[]={
 {0x0601356a,14,11,0},{0x06013570,14,2,1},{0x0601378c,14,13,0},
 {0x06013792,14,2,1},{0x0601484e,14,9,0},{0x06014854,14,2,1},
 {0x0601294a,13,12,0},{0x06012950,13,2,1}};
static const int32_t positions[]={INT_MIN,-129,-113,-112,-111,-97,-96,-95,-49,-48,-47,-33,-32,-31,-17,-16,-15,-1,0,
 319,320,335,336,351,352,367,368,383,384,415,416,431,432,447,448,511,512,INT_MAX};
static void execute(saturn *s,const site *p,int32_t x,int32_t bound,unsigned alias,int expected){
 sh2 *cpu=&s->master;uint32_t registers[16];
 for(unsigned n=0;n<16;++n)cpu->r[n]=0x12340000u+n;
 cpu->r[p->m]=(uint32_t)bound;cpu->r[p->n]=(uint32_t)x;memcpy(registers,cpu->r,sizeof(registers));
 cpu->pc=p->pc|alias;cpu->sr=0xa5a500f0u|(checks&1u);uint32_t before_sr=cpu->sr;uint64_t cycles=cpu->cycles;
 check(sh2_step(cpu)==1,"compiled comparison executes");
 check(cpu->pc==(p->pc|alias)+2 && cpu->cycles==cycles+1,"PC and instruction clock unchanged");
 check(!memcmp(registers,cpu->r,sizeof(registers)),"tile-step and operand registers remain untouched");
 check(cpu->sr==((before_sr&~1u)|(unsigned)expected),"signed comparison matches the independent view bounds");
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 saturn *s=calloc(1,sizeof(*s));if(!s)return 2;saturn_init(s);
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;
 size_t bytes=fread(s->wram_h+0x8000,1,0xf8000,f);fclose(f);check(bytes>0,"resident program loaded");
 sh2_reset(&s->master,s,0,sites[0].pc,0x060ff000);
 check(!alpha_saturn_viewport_width(s,352),"hardware width is not a public native canvas choice");
 for(unsigned mode=0;mode<3;++mode)for(unsigned enabled=0;enabled<2;++enabled){
  if(!mode && enabled)continue;
  alpha_saturn_viewport_detach(s);unsigned width=mode==1?384:512;
  if(mode){check(alpha_saturn_viewport_width(s,width),"create native viewport context");check(alpha_saturn_viewport_features(s,enabled),"configure policy");}
  for(unsigned resolution=0;resolution<2;++resolution){
   int source_w=resolution?352:320;s->vdp2_reg[0]=0x8000u|resolution;
   for(unsigned alias=0;alias<2;++alias)for(unsigned i=0;i<sizeof(sites)/sizeof(sites[0]);++i)for(unsigned n=0;n<sizeof(positions)/sizeof(positions[0]);++n){
    const site *p=&sites[i];int32_t bound=p->right?352:-16,limit=bound;
    if(mode && enabled){int origin=((int)width-source_w)/2;limit=p->right?source_w+origin:-16-origin;}
    execute(s,p,positions[n],bound,alias?0x20000000u:0,positions[n]>=limit);
   }
  }
  alpha_saturn_viewport_status status;alpha_saturn_viewport_status_get(s,&status);check(!status.fault,"all valid retail code contexts passed");
 }
 alpha_saturn_viewport_detach(s);check(alpha_saturn_viewport_width(s,512),"guard-test viewport");s->vdp2_reg[0]=0x8001;
 check(alpha_saturn_viewport_features(s,1),"enable guard test");execute(s,&sites[0],-50,-17,0,0);
 alpha_saturn_viewport_status status;alpha_saturn_viewport_status_get(s,&status);check(status.fault && status.fault_bound==-17,"unexpected bound is reported before adaptation");
 check(alpha_saturn_viewport_features(s,1),"reset context validation");unsigned at=(sites[0].pc&~63u)-0x06000000u;
 s->wram_h[at]^=1;execute(s,&sites[0],-50,-16,0,0);alpha_saturn_viewport_status_get(s,&status);
 check(status.fault && status.fault_pc==sites[0].pc,"resident-code mismatch is reported before adaptation");
 s->wram_h[at]^=1;check(alpha_saturn_viewport_features(s,1),"revalidate restored context");execute(s,&sites[0],-95,-16,0x20000000u,1);
 alpha_saturn_viewport_status_get(s,&status);check(!status.fault && status.adjusted[0]==1,"restored code selects the valid extended comparison");
 alpha_saturn_viewport_detach(s);alpha_saturn_viewport_status_get(s,&status);check(status.width==0 && status.features==0,"viewport lifetime ends cleanly");
 printf("{\"passed\":true,\"checks\":%u,\"compiled_comparisons\":%llu,\"sites\":%u,\"canvas_widths\":[384,512],\"source_widths\":[320,352],\"operand_registers_preserved\":true,\"clock_semantics_preserved\":true}\n",checks,(unsigned long long)alpha_sh2_compiled_instructions,(unsigned)(sizeof(sites)/sizeof(sites[0])));
 free(s);return 0;
}
