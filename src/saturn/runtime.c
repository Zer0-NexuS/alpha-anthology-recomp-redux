/* Native host boundary over the verified static CPU/platform path. */
#include "runtime.h"
#include "saturn.h"
#include "disc.h"
#include "sh2_native_registry.h"
#include "m68k_native_registry.h"
#include "controller_ports.h"
#include "canvas.h"
#include "chd_disc.h"
#include "translation.h"
#include "viewport.h"
#include "loading.h"
#include "native_boot.h"
#include "startup_trace.h"
#ifdef ALPHA_SATURN_MEDNAFEN
#include "mednafen_cpu.h"
#endif
#ifdef ALPHA_SATURN_D3D11
#include "gpu_capture.h"
#endif
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
struct alpha_saturn_runtime {
 saturn *machine;disc media;iso_fs files;int media_open,files_open,fatal;
 alpha_saturn_canvas *canvas;
 unsigned paced_hidden_fields;
 uint64_t main_count,sound_count;char error[256];
#ifdef ALPHA_SATURN_GPU_DIAGNOSTIC
 const iso_entry *music_probe;uint64_t music_probe_field;int music_mixer_reported;
#endif
};
#ifdef ALPHA_SATURN_GPU_DIAGNOSTIC
/* Read-only timing evidence for the reported stage-music delay. A populated
 * and routed SCSP music pair is distinct from the SDL device queue; report
 * the actual game field so those two boundaries can be reconciled. */
static void music_probe(alpha_saturn_runtime *r){
 const saturn *s=r->machine;
 if(!s->cd.playing||s->cd.cdda_play||s->cd.fad<150u)return;
 const uint32_t lba=s->cd.fad-150u;const iso_entry *entry=r->music_probe;
 if(!entry||lba<entry->lba||lba>=entry->lba+(entry->size+2047u)/2048u){
  entry=NULL;
  for(int i=0;i<r->files.nentries;++i){const iso_entry *e=&r->files.entries[i];if(strstr(e->path,".MUS")&&lba>=e->lba&&lba<e->lba+(e->size+2047u)/2048u){entry=e;break;}}
  r->music_probe=entry;r->music_probe_field=s->frames;r->music_mixer_reported=0;
  if(entry)fprintf(stderr,"SATURN_MUSIC_STREAM field=%llu file=%s offset_sectors=%u read_speed=%u phase=%u/%u/%u\n",(unsigned long long)s->frames,entry->path,lba-entry->lba,s->cd.read_speed,s->wram_h[0x5da79],s->wram_h[0x5da7d],s->wram_h[0x5da81]);
 }
 if(!entry||r->music_mixer_reported)return;
 for(unsigned slot=14;slot<=15;++slot){
  const scsp_slot *voice=&s->scsp_slot[slot];unsigned level=s->scsp_reg[(slot*32u+12u)/2u]&255u,route=(s->scsp_reg[(slot*32u+22u)/2u]>>13)&7u;
  if(voice->active&&voice->env<0x3c0u&&level<255u&&route&&abs(voice->output)>2){
   fprintf(stderr,"SATURN_MUSIC_MIXER_READY field=%llu file=%s fields_since_stream=%llu slots_14_15=[%d,%d] device_output_not_measured=true\n",(unsigned long long)s->frames,entry->path,(unsigned long long)(s->frames-r->music_probe_field),s->scsp_slot[14].output,s->scsp_slot[15].output);r->music_mixer_reported=1;break;
  }
 }
}
#endif
static uint64_t main_counter(void){
#ifdef ALPHA_SATURN_REFERENCE_CPU
 return 0;
#else
 return alpha_sh2_compiled_instructions;
#endif
}
static uint64_t sound_counter(void){
#if defined(ALPHA_SATURN_REFERENCE_CPU) || defined(ALPHA_SATURN_REFERENCE_SOUND)
 return 0;
#else
 return alpha_sound_compiled_instructions;
#endif
}
int bios_rom_load(saturn *,const char *,char *,size_t);
void bios_reset_vector(saturn *,uint32_t *,uint32_t *);
static int fail(alpha_saturn_runtime *r,const char *text){snprintf(r->error,sizeof(r->error),"%s",text);return 0;}
static int healthy(alpha_saturn_runtime *r){
 if(!r || !r->machine || r->fatal)return 0;
 saturn *s=r->machine;sh2 *cpu=s->master.halted?&s->master:s->slave_enabled&&s->slave.halted?&s->slave:NULL;
 if(cpu){
  snprintf(r->error,sizeof(r->error),"Saturn %s CPU stopped at %08X: %s",cpu->is_slave?"slave":"main",cpu->fault_pc,cpu->fault?cpu->fault:"native execution fault");
  r->fatal=1;return 0;
 }
 if(s->sound_on && s->sound_cpu.halted){
  snprintf(r->error,sizeof(r->error),"Saturn sound CPU stopped at %08X",s->sound_cpu.pc);r->fatal=1;return 0;
 }
 return 1;
}
void alpha_saturn_destroy(alpha_saturn_runtime *r){
 if(!r)return;
#ifdef ALPHA_SATURN_MEDNAFEN
 if(r->machine)alpha_mednafen_detach(r->machine);
#endif
 alpha_saturn_canvas_unbind(r->canvas);alpha_saturn_canvas_destroy(r->canvas);
 if(r->machine){alpha_saturn_system_detach(r->machine);alpha_saturn_loading_detach(r->machine);alpha_saturn_viewport_detach(r->machine);alpha_saturn_pad2_detach(r->machine);free(r->machine->cd.part);free(r->machine->cd.part_fad);free(r->machine->cd.xfer);free(r->machine);}
 if(r->files_open)iso_free(&r->files);
 if(r->media_open)disc_close(&r->media);
 free(r);
}
alpha_saturn_runtime *alpha_saturn_create(const char *disc_path,const char *bios_path,char *error,size_t error_size){return alpha_saturn_create_with_options(disc_path,bios_path,NULL,error,error_size);}
alpha_saturn_runtime *alpha_saturn_create_with_options(const char *disc_path,const char *bios_path,const alpha_saturn_runtime_options *options,char *error,size_t error_size){
#ifdef ALPHA_SATURN_MEDNAFEN
 fprintf(stderr,"SATURN_CPU_BACKEND Mednafen=1.32.1 core=SH7095 execution=interpreter dual_SH2=true old_main_AOT=false renderer=Direct3D11 BIOS_required=false\n");
#endif
 alpha_saturn_runtime *r=calloc(1,sizeof(*r));
 if(!r){if(error&&error_size)snprintf(error,error_size,"Cannot allocate Saturn runtime");return NULL;}
 if(!disc_path||!*disc_path){fail(r,"A Saturn game path is required");goto invalid;}
 alpha_saturn_startup_stage("disc open");if(disc_open(&r->media,disc_path)){fail(r,r->media.err);goto invalid;}r->media_open=1;
 saturn_ip ip;
 if(ip_read(&r->media,&ip) || !alpha_saturn_supported_ip(&ip)){
  fail(r,"The selected game is not the supported Saturn Zero 3 version");goto invalid;
 }
 if(options&&options->translation_path&&*options->translation_path){
  alpha_saturn_startup_stage("English translation preparation");
  if(!alpha_saturn_translation_attach(&r->media,options->translation_path,options->translation_verification_cache,options->progress,options->progress_user,r->error,sizeof(r->error)))goto invalid;
 }
 alpha_saturn_startup_stage("disc filesystem");if(iso_read(&r->media,&r->files)){fail(r,"Cannot read the Saturn game filesystem");goto invalid;}r->files_open=1;
 r->machine=calloc(1,sizeof(*r->machine));
 if(!r->machine){fail(r,"Cannot allocate Saturn game memory");goto invalid;}
 alpha_saturn_startup_stage("machine memory initialization");saturn *s=r->machine;saturn_init(s);s->area_code=1;s->smpc_ste=1;
 s->cd.part=calloc(CD_NUM_PARTS,CD_PART_SECTORS*2048u);
 s->cd.part_fad=calloc(CD_NUM_PARTS,CD_PART_SECTORS*sizeof(uint32_t));
 s->cd.xfer=calloc(1,CD_PART_SECTORS*2048u);
 if(!s->cd.part||!s->cd.part_fad||!s->cd.xfer){fail(r,"Cannot allocate Saturn game transfer buffers");goto invalid;}
 cdb_init(s,&r->media,&r->files);
#ifdef ALPHA_SATURN_REFERENCE_BOOT
 if(!bios_path||!*bios_path||bios_rom_load(s,bios_path,r->error,sizeof(r->error)))goto invalid;
 uint32_t pc,sp;bios_reset_vector(s,&pc,&sp);
 if(pc!=0x20000200u || sp!=0x06002000u || memcmp(s->bios+0x800,"BTR_1.00D1940921",sizeof("BTR_1.00D1940921")-1)){
  fail(r,"The selected Saturn firmware is not supported by this build");goto invalid;
 }
 sh2_reset(&s->master,s,0,pc,sp);
#else
 (void)bios_path; /* Retained diagnostic API argument; never read by the port. */
 alpha_saturn_startup_stage("native entry setup");if(!alpha_saturn_native_boot(s,&r->media,&r->files,r->error,sizeof(r->error)))goto invalid;
#endif
 if(!alpha_saturn_pad2_attach(s)){fail(r,"Cannot allocate Saturn controller input");goto invalid;}
 if(!alpha_saturn_loading_enable(s,1)){fail(r,"Cannot allocate Saturn resource loader");goto invalid;}
 if(!alpha_saturn_loading_hide(s,1)){fail(r,"Cannot configure Saturn loading transitions");goto invalid;}
 if(error&&error_size)*error=0;
 return r;
invalid:
 if(error&&error_size)snprintf(error,error_size,"%s",r->error);
 alpha_saturn_destroy(r);return NULL;
}
static int step_field(alpha_saturn_runtime *r){
 if(!healthy(r))return 0;
 uint64_t main=main_counter(),sound=sound_counter();
 alpha_saturn_canvas_bind(r->canvas);
 alpha_saturn_loading_frame_begin(r->machine);
 alpha_saturn_viewport_prepare_field(r->machine);
 saturn_run_field(r->machine);
#ifdef ALPHA_SATURN_GPU_DIAGNOSTIC
 music_probe(r);
#endif
 alpha_saturn_canvas_unbind(r->canvas);
#ifdef ALPHA_SATURN_D3D11
 if(!alpha_saturn_canvas_matches(r->canvas,r->error,sizeof(r->error))){r->fatal=1;return 0;}
#endif
 r->main_count+=main_counter()-main;r->sound_count+=sound_counter()-sound;
 alpha_saturn_viewport_status view;alpha_saturn_viewport_status_get(r->machine,&view);
 if(view.fault){snprintf(r->error,sizeof(r->error),"Saturn viewport context mismatch at %08X (bound %d)",view.fault_pc,view.fault_bound);r->fatal=1;return 0;}
 alpha_saturn_loading_status loading;alpha_saturn_loading_status_get(r->machine,&loading);
 if(loading.fault){r->fatal=1;return fail(r,"Saturn data-loader context mismatch");}
 return healthy(r);
}
static int hide_field(alpha_saturn_runtime *r){
 alpha_saturn_loading_hidden_field(r->machine);
#ifdef ALPHA_SATURN_D3D11
 if(!alpha_saturn_canvas_gpu_flush(r->canvas,0))return fail(r,"Cannot submit hidden GPU commands");
#endif
 return 1;
}
int alpha_saturn_step_paced(alpha_saturn_runtime *r,int *present){
 if(!present||!step_field(r))return 0;
 alpha_saturn_loading_status loading;alpha_saturn_loading_status_get(r->machine,&loading);
 *present=!loading.screen_active;
 if(*present){r->paced_hidden_fields=0;return 1;}
 if(++r->paced_hidden_fields>1200){r->fatal=1;return fail(r,"Saturn loading transition did not finish");}
 return hide_field(r);
}
int alpha_saturn_step(alpha_saturn_runtime *r){
 if(!step_field(r))return 0;
 for(unsigned hidden=0;;++hidden){
  alpha_saturn_loading_status loading;alpha_saturn_loading_status_get(r->machine,&loading);
  if(!loading.screen_active)return 1;
  if(hidden>=1200){r->fatal=1;return fail(r,"Saturn loading transition did not finish");}
  /* The original initialization still executes in order. These fields are
   * unpaced and never submitted as presentation frames or audible backlog. */
  int16_t stereo[2048];while(alpha_saturn_audio(r,stereo,1024)){}
  if(!hide_field(r))return 0;
  if(!step_field(r))return 0;
 }
}
int alpha_saturn_pad(alpha_saturn_runtime *r,unsigned port,uint16_t buttons){
 if(!healthy(r))return 0;
 if(port>1)return fail(r,"Invalid Saturn controller port");
 if(buttons&0x0700u)return fail(r,"Invalid Saturn controller buttons");
 if(port==1){if(!alpha_saturn_pad2_set(r->machine,buttons))return fail(r,"Saturn controller input is unavailable");}
 else{r->machine->pad1_lo=buttons;r->machine->pad1_hi=buttons>>8;}
 r->error[0]=0;return 1;
}
void alpha_saturn_get_status(const alpha_saturn_runtime *r,alpha_saturn_status *out){
 if(!out)return;
 memset(out,0,sizeof(*out));if(!r||!r->machine)return;
 const saturn *s=r->machine;out->fields=s->frames;out->machine_cycles=s->clk;
 out->compiled_main=r->main_count;out->compiled_sound=r->sound_count;
 out->master_pc=s->master.pc;out->slave_pc=s->slave.pc;out->sound_pc=s->sound_cpu.pc;out->halted=r->fatal;
}
uint32_t alpha_saturn_scene_key(const alpha_saturn_runtime *r){
 if(!r||!r->machine)return 0;const uint8_t *p=r->machine->wram_h;
 return ((uint32_t)p[0x5da75]<<24)|((uint32_t)p[0x5da79]<<16)|((uint32_t)p[0x5da7d]<<8)|p[0x5da81];
}
const char *alpha_saturn_error(const alpha_saturn_runtime *r){return r?r->error:"Saturn runtime is unavailable";}
size_t alpha_saturn_audio(alpha_saturn_runtime *r,int16_t *stereo,size_t frames){
 if(!r||!r->machine||!stereo||frames>UINT32_MAX)return 0;
 return sound_drain(r->machine,stereo,(uint32_t)frames);
}
#ifndef ALPHA_SATURN_D3D11
int alpha_saturn_source_frame(alpha_saturn_runtime *r,uint32_t *argb,size_t pixels,int *width,int *height){
 if(!healthy(r)||!argb||!width||!height)return 0;
 int w,h;vdp2_display_size(r->machine,&w,&h);
 if(w<1||w>704||h<1||h>512||pixels<(size_t)w*h)return fail(r,"Invalid Saturn frame buffer");
 vdp2_render(r->machine,argb,w,h,0);*width=w;*height=h;return 1;
}
#endif
size_t alpha_saturn_backup_size(void){return BUP_SIZE;}
int alpha_saturn_screen(alpha_saturn_runtime *r,unsigned width){
 if(!healthy(r))return 0;
 if(width!=384 && width!=512)return fail(r,"Unsupported Saturn screen mode");
 if(!r->canvas)r->canvas=alpha_saturn_canvas_create(r->machine);
 if(!r->canvas || !alpha_saturn_canvas_viewport(r->canvas,width))return fail(r,"Cannot configure Saturn presentation");
 if(!alpha_saturn_viewport_width(r->machine,width))return fail(r,"Cannot allocate Saturn viewport state");
 if(!alpha_saturn_viewport_features(r->machine,ALPHA_SATURN_VIEWPORT_CULLING|ALPHA_SATURN_VIEWPORT_PLAYER_BOUNDS|ALPHA_SATURN_VIEWPORT_METERS))return fail(r,"Cannot configure Saturn viewport policy");
 r->error[0]=0;return 1;
}
int alpha_saturn_max_meter(alpha_saturn_runtime *r,int enabled){
 if(!healthy(r))return 0;
 return alpha_saturn_viewport_set_max_meter(r->machine,enabled)
     ?1:fail(r,"Configure the Saturn screen before selecting a power meter");
}
#ifdef ALPHA_SATURN_D3D11
int alpha_saturn_gpu_configure(alpha_saturn_runtime *r,void *u,alpha_saturn_gpu_dispatch dispatch){
 return healthy(r)&&alpha_saturn_canvas_gpu_configure(r->canvas,u,dispatch);
}
int alpha_saturn_gpu_present(alpha_saturn_runtime *r){
 if(!healthy(r))return 0;
 if(!alpha_saturn_canvas_gpu_flush(r->canvas,1)){alpha_saturn_canvas_matches(r->canvas,r->error,sizeof(r->error));return 0;}return 1;
}
#else
int alpha_saturn_frame(alpha_saturn_runtime *r,uint32_t *argb,size_t pixels,int *width,int *height){
 if(!healthy(r))return 0;
 if(!alpha_saturn_canvas_frame(r->canvas,argb,pixels,width,height))return fail(r,"Saturn presentation frame is unavailable");
 r->error[0]=0;return 1;
}
#endif
int alpha_saturn_backup_read(const alpha_saturn_runtime *r,void *out,size_t size){
 if(!r||!r->machine||!out||size!=BUP_SIZE)return 0;
 memcpy(out,r->machine->bup,size);return 1;
}
int alpha_saturn_backup_write(alpha_saturn_runtime *r,const void *data,size_t size){
 if(!healthy(r)||!data||size!=BUP_SIZE)return 0;
 memcpy(r->machine->bup,data,size);return 1;
}
#ifdef ALPHA_SATURN_DIAGNOSTICS
int alpha_saturn_diagnostic_loading(alpha_saturn_runtime *r,int enabled){
 return healthy(r)&&alpha_saturn_loading_enable(r->machine,enabled);
}
int alpha_saturn_diagnostic_hide_loading(alpha_saturn_runtime *r,int enabled){
 return healthy(r)&&alpha_saturn_loading_hide(r->machine,enabled);
}
const void *alpha_saturn_diagnostic_machine(const alpha_saturn_runtime *r){return r?r->machine:NULL;}
int alpha_saturn_diagnostic_enable_canvas_mirror(alpha_saturn_runtime *r){
 if(!healthy(r))return 0;
 if(!r->canvas)r->canvas=alpha_saturn_canvas_create(r->machine);
 return r->canvas?1:fail(r,"Cannot allocate Saturn presentation buffers");
}
int alpha_saturn_diagnostic_canvas_matches(alpha_saturn_runtime *r){
 return healthy(r) && alpha_saturn_canvas_matches(r->canvas,r->error,sizeof(r->error));
}
int alpha_saturn_diagnostic_culling(alpha_saturn_runtime *r,int enable){
 if(!healthy(r))return 0;
 return alpha_saturn_viewport_features(r->machine,enable?ALPHA_SATURN_VIEWPORT_CULLING:0)?1:fail(r,"Configure the Saturn screen before viewport diagnostics");
}
int alpha_saturn_diagnostic_viewport_features(alpha_saturn_runtime *r,unsigned flags){
 if(!healthy(r))return 0;
 return alpha_saturn_viewport_features(r->machine,flags)?1:fail(r,"Invalid diagnostic viewport features");
}
void alpha_saturn_diagnostic_viewport(const alpha_saturn_runtime *r,alpha_saturn_viewport_status *out){
 alpha_saturn_viewport_status_get(r?r->machine:NULL,out);
}
int alpha_saturn_diagnostic_child_disc(alpha_saturn_runtime *r,const char *path){
 if(!healthy(r)||!path||!r->media.chd_context)return 0;
 disc *fresh=calloc(1,sizeof(*fresh));if(!fresh)return fail(r,"Cannot allocate diagnostic disc reader");
 if(disc_open(fresh,path)){fail(r,fresh->err);free(fresh);return 0;}
 saturn_ip ip;
 int translated=alpha_saturn_translation_active(&r->media);
 int same=!ip_read(fresh,&ip)&&ip.valid&&!strcmp(ip.product_no,"T-1246G")&&!strcmp(ip.version,"V1.002")&&fresh->nfiles==0;
 if(same&&translated)same=alpha_saturn_translation_diagnostic_rebind(&r->media,fresh);
 else if(same)same=fresh->ntracks==r->media.ntracks&&fresh->total_sectors==r->media.total_sectors&&
  fresh->pregap_in_file==r->media.pregap_in_file&&!memcmp(fresh->tracks,r->media.tracks,sizeof(fresh->tracks));
 if(!same){disc_close(fresh);free(fresh);return fail(r,"Diagnostic disc identity changed");}
 /* No close of the inherited FILE: fclose can seek/flush a shared offset. */
 if(!translated)r->media=*fresh;free(fresh);return 1;
}
#endif
