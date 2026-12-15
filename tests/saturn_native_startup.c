/* Fresh game startup without a firmware file or a resumed machine. */
#include "runtime.h"
#include "runtime_diagnostics.h"
#include "saturn.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
int main(int argc,char **argv){
#ifdef ALPHA_SATURN_REFERENCE_BOOT
 if(argc!=5)return 2;
#else
 if(argc!=4)return 2;
#endif
 setvbuf(stdout,NULL,_IOLBF,0);char error[256];
 alpha_saturn_runtime *r=alpha_saturn_create(argv[1],
#ifdef ALPHA_SATURN_REFERENCE_BOOT
 argv[4],
#else
 NULL,
#endif
 error,sizeof(error));
 if(!r){fprintf(stderr,"%s\n",error);return 1;}
 if(!alpha_saturn_screen(r,512))return 1;
 unsigned fields=strtoul(argv[2],NULL,0),every=120,first=1;
 const char *capture_every=getenv("ALPHA_STARTUP_CAPTURE_EVERY");
 if(capture_every){every=strtoul(capture_every,NULL,0);if(!every)every=120;}
 const char *capture_first=getenv("ALPHA_STARTUP_CAPTURE_FIRST");
 if(capture_first)first=strtoul(capture_first,NULL,0);
 uint32_t *pixels=malloc(512u*224u*4u);int ok=pixels!=NULL;
 struct timespec begin,end;clock_gettime(CLOCK_MONOTONIC,&begin);
 for(unsigned i=0;ok&&i<fields;++i){
  ok=alpha_saturn_step(r);
  int16_t audio[4096];alpha_saturn_audio(r,audio,2048);
  const saturn *s=alpha_saturn_diagnostic_machine(r);
#ifndef ALPHA_SATURN_REFERENCE_BOOT
  for(unsigned b=0;b<BIOS_SIZE;++b)if(s->bios[b]){fputs("Unexpected firmware bytes\n",stderr);ok=0;break;}
#endif
  if(((i+1>=first)&&(i%every)==every-1)||!ok){
   int w,h;alpha_saturn_status st;alpha_saturn_get_status(r,&st);
   printf("STARTUP field=%u cycles=%llu main=%08x slave=%08x sound=%08x halt=%d\n",i+1,(unsigned long long)st.machine_cycles,st.master_pc,st.slave_pc,st.sound_pc,st.halted);
   printf("STARTUP_STATE phase=%08x sub=%08x movie=%u tvmd=%04x\n",bus_r32((saturn*)s,0x0607997cu),bus_r32((saturn*)s,0x06079980u),bus_r8((saturn*)s,0x06079984u),s->vdp2_reg[0]);
   if(alpha_saturn_frame(r,pixels,512u*224u,&w,&h)){char path[1024];snprintf(path,sizeof(path),"%s-%04u.png",argv[3],i+1);if(png_write(path,pixels,w,h))ok=0;}
   if(alpha_saturn_source_frame(r,pixels,512u*224u,&w,&h)){char path[1024];snprintf(path,sizeof(path),"%s-%04u.source.png",argv[3],i+1);if(png_write(path,pixels,w,h))ok=0;}
  }
 }
 clock_gettime(CLOCK_MONOTONIC,&end);double seconds=end.tv_sec-begin.tv_sec+(end.tv_nsec-begin.tv_nsec)*1e-9;
 const saturn *s=alpha_saturn_diagnostic_machine(r);
 printf("STARTUP_RESULT ok=%d seconds=%.6f fields=%llu interrupts=%llu firmware_empty=%d\n",ok,seconds,(unsigned long long)s->frames,(unsigned long long)s->irqs_taken,s->bios[0]==0&&s->bios[1]==0&&s->bios[2]==0);
 if(!ok){
  fprintf(stderr,"%s\n",alpha_saturn_error(r));
  for(unsigned j=64;j>0;--j)fprintf(stderr,"PATH %08x\n",s->mring[(s->mring_head-j)&255u]);
  for(unsigned j=0;j<16;++j)fprintf(stderr,"REG r%u=%08x\n",j,s->master.r[j]);
  fprintf(stderr,"MASTER_CONTROL vbr=%08x sr=%08x pr=%08x sp=%08x irqmask=%08x ipend=%08x\n",s->master.vbr,s->master.sr,s->master.pr,s->master.r[15],s->scu_reg[0xa0/4],s->scu_ipend);
  for(unsigned j=0x40;j<0x60;++j)fprintf(stderr,"VECTOR %02x=%08x hits=%llu\n",j,bus_r32((saturn*)s,s->master.vbr+j*4u),(unsigned long long)s->irqvec_hist[j]);
  for(unsigned j=64;j>0;--j)fprintf(stderr,"SLAVE_PATH %08x\n",s->sring[(s->sring_head-j)&255u]);
  for(unsigned j=0;j<16;++j)fprintf(stderr,"SLAVE_REG r%u=%08x\n",j,s->slave.r[j]);
  fprintf(stderr,"SLAVE_CONTROL vbr=%08x sr=%08x pr=%08x sp=%08x\n",s->slave.vbr,s->slave.sr,s->slave.pr,s->slave.r[15]);
 }
 free(pixels);alpha_saturn_destroy(r);return ok?0:1;
}
