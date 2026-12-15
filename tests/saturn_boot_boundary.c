/* Same bounded platform/firmware harness for separate native and reference CPUs. */
#include "saturn.h"
#include "disc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef ALPHA_NATIVE_SH2
#include "sh2_native_registry.h"
#endif
#ifdef ALPHA_NATIVE_SOUND
#include "m68k_native_registry.h"
#endif
static saturn s;
int bios_rom_load(saturn *,const char *,char *,size_t);
void bios_reset_vector(saturn *,uint32_t *,uint32_t *);
static void save(const char *prefix,const char *name,const void *data,size_t size){
 char path[1024];snprintf(path,sizeof(path),"%s.%s",prefix,name);FILE *f=fopen(path,"wb");
 if(!f || fwrite(data,1,size,f)!=size || fclose(f)){fprintf(stderr,"Cannot save boundary %s\n",path);exit(3);}
}
int main(int argc,char **argv){
 if(argc!=5)return 2;
 disc d;iso_fs fs;char error[256];
 if(disc_open(&d,argv[1])){fprintf(stderr,"%s\n",d.err);return 2;}
 if(iso_read(&d,&fs)){fprintf(stderr,"%s\n",d.err);disc_close(&d);return 2;}
 saturn_init(&s);s.area_code=1;s.smpc_ste=1;
 smpc_padseq_load_env(&s);
 cdb_init(&s,&d,&fs);
 if(bios_rom_load(&s,argv[2],error,sizeof(error))){fprintf(stderr,"%s\n",error);return 2;}
 uint32_t pc,sp;bios_reset_vector(&s,&pc,&sp);sh2_reset(&s.master,&s,0,pc,sp);
 uint64_t limit=strtoull(argv[3],NULL,0),steps=0;
 while(s.clk<limit && !s.master.halted && !(s.slave_enabled&&s.slave.halted))steps+=saturn_run_field(&s);
 for(unsigned core=0;core<2;++core){
  sh2 *c=core?&s.slave:&s.master;
  uint32_t cpu[29];memcpy(cpu,c->r,sizeof(c->r));
  cpu[16]=c->pc;cpu[17]=c->pr;cpu[18]=c->sr;cpu[19]=c->gbr;cpu[20]=c->vbr;
  cpu[21]=c->mach;cpu[22]=c->macl;cpu[23]=c->sleeping;cpu[24]=c->halted;
  cpu[25]=c->cycles;cpu[26]=c->cycles>>32;cpu[27]=c->run_target;cpu[28]=c->run_target>>32;
  save(argv[4],core?"slave":"master",cpu,sizeof(cpu));
 }
 save(argv[4],"wram_l",s.wram_l,sizeof(s.wram_l));save(argv[4],"wram_h",s.wram_h,sizeof(s.wram_h));
 save(argv[4],"dram4",s.alpha_dram4,sizeof(s.alpha_dram4));
 save(argv[4],"vdp1_vram",s.vdp1_vram,sizeof(s.vdp1_vram));save(argv[4],"vdp1_fb",s.vdp1_fb,sizeof(s.vdp1_fb));
 save(argv[4],"vdp2_vram",s.vdp2_vram,sizeof(s.vdp2_vram));save(argv[4],"cram",s.cram,sizeof(s.cram));
 save(argv[4],"sound_ram",s.sound_ram,sizeof(s.sound_ram));
 if(getenv("ALPHA_SATURN_SOUND_BOUNDARY")){
  m68k *m=&s.sound_cpu;uint32_t cpu[28];
  memcpy(cpu,m->d,sizeof(m->d));memcpy(cpu+8,m->a,sizeof(m->a));
  cpu[16]=m->pc;cpu[17]=m->usp;cpu[18]=m->ssp;cpu[19]=m->sr;
  cpu[20]=m->stopped;cpu[21]=m->halted;cpu[22]=m->in_exception;cpu[23]=m->stepping;
  cpu[24]=m->cycles;cpu[25]=m->cycles>>32;cpu[26]=m->irq_level;cpu[27]=m->irq_vector;
  save(argv[4],"sound_cpu",cpu,sizeof(cpu));
  save(argv[4],"scsp_regs",s.scsp_reg,sizeof(s.scsp_reg));
  save(argv[4],"scsp_slots",s.scsp_slot,sizeof(s.scsp_slot));
  save(argv[4],"scsp_dsp",&s.dsp,sizeof(s.dsp));
  save(argv[4],"scu_dsp",&s.scu_dsp,sizeof(s.scu_dsp));
  printf("SOUND_BOUNDARY pc=%08x cycles=%llu halted=%d nonsilent=%llu\n",m->pc,
   (unsigned long long)m->cycles,m->halted,(unsigned long long)s.snd_nonsilent);
  if(m->halted)return 5;
 }
 if(getenv("ALPHA_SATURN_BOUNDARY_CAPTURE")){
  int width,height;char path[1024];
  static uint32_t pixels[704*512];
  vdp2_display_size(&s,&width,&height);
  if(width<1 || width>704 || height<1 || height>512)return 4;
  vdp2_render(&s,pixels,width,height,1);
  snprintf(path,sizeof(path),"%s.png",argv[4]);
  if(png_write(path,pixels,width,height))return 4;
  printf("CAPTURE width=%d height=%d path=%s\n",width,height,path);
 }
 printf("BOUNDARY clk=%llu fields=%llu master_pc=%08x slave_pc=%08x sound_on=%d master_halted=%d slave_halted=%d\n",
  (unsigned long long)s.clk,(unsigned long long)s.frames,s.master.pc,s.slave.pc,s.sound_on,s.master.halted,s.slave.halted);
#ifdef ALPHA_NATIVE_SH2
 printf("SH2 compiled=%llu interpreted=0\n",(unsigned long long)alpha_sh2_compiled_instructions);
#endif
#ifdef ALPHA_NATIVE_SOUND
 printf("SOUND compiled=%llu interpreted=0\n",(unsigned long long)alpha_sound_compiled_instructions);
 printf("Main and sound CPUs use fixed compiled instructions; final game presentation is not accepted yet.\n");
#else
 printf("This diagnostic still uses the separate reference 68000 sound CPU; no native game acceptance.\n");
#endif
 iso_free(&fs);disc_close(&d);return s.master.halted||(s.slave_enabled&&s.slave.halted)?1:0;
}
