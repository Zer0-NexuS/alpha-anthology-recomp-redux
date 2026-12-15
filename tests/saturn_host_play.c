/* Same native-host workflow with separately linked native/reference CPUs. */
#include "runtime.h"
#include "runtime_diagnostics.h"
#include "saturn.h"
#include "loading.h"
#include <sodium.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
typedef struct {uint64_t cycle;unsigned port;uint16_t buttons;} event;
static event events[512];
static unsigned viewport;
#include "../tools/saturn_state_digest.h"
static int capture(alpha_saturn_runtime *r,const char *prefix,uint64_t mark){
 char path[1024];uint32_t *pixels=malloc(704u*512u*4u);int w,h;
 if(!pixels)return 0;
 if(viewport){
  if(!alpha_saturn_frame(r,pixels,704u*512u,&w,&h)){free(pixels);return 0;}
  uint32_t *source=malloc(704u*512u*4u);int sw,sh;
  if(!source||!alpha_saturn_source_frame(r,source,704u*512u,&sw,&sh)){free(source);free(pixels);return 0;}
  int ox=(w-sw)/2,oy=(h-sh)/2;unsigned differences=0;
  for(int y=0;y<sh;++y)for(int x=0;x<sw;++x){
   int dx=x+ox,dy=y+oy;
   if((unsigned)dx<(unsigned)w && (unsigned)dy<(unsigned)h)differences+=source[y*sw+x]!=pixels[dy*w+dx];
  }
  snprintf(path,sizeof(path),"%s-%llu.source.png",prefix,(unsigned long long)mark);
  int error=png_write(path,source,sw,sh);free(source);
  if(error||differences){
   snprintf(path,sizeof(path),"%s-%llu.png",prefix,(unsigned long long)mark);png_write(path,pixels,w,h);
   fprintf(stderr,"CANVAS_SOURCE_DIFFERENCE mark=%llu pixels=%u\n",(unsigned long long)mark,differences);free(pixels);return 0;
  }
 }else if(!alpha_saturn_source_frame(r,pixels,704u*512u,&w,&h)){free(pixels);return 0;}
 snprintf(path,sizeof(path),"%s-%llu.png",prefix,(unsigned long long)mark);
 if(png_write(path,pixels,w,h)){free(pixels);return 0;}free(pixels);
 const saturn *s=alpha_saturn_diagnostic_machine(r);saturn *copy=malloc(sizeof(*copy));if(!copy)return 0;memcpy(copy,s,sizeof(*copy));
 copy->master.sys=NULL;copy->master.fault=NULL;copy->master.if_page=NULL;
 copy->slave.sys=NULL;copy->slave.fault=NULL;copy->slave.if_page=NULL;copy->sound_cpu.sys=NULL;copy->cur=NULL;
 copy->cd.disc=NULL;copy->cd.iso=NULL;copy->cd.xfer=NULL;copy->cd.part=NULL;copy->cd.part_fad=NULL;
 copy->vdp1_fb_override=NULL;copy->vdp1_mesh_override=NULL;
 snprintf(path,sizeof(path),"%s-%llu.render.bin",prefix,(unsigned long long)mark);FILE *f=fopen(path,"wb");
 int ok=f && fwrite(copy,1,sizeof(*copy),f)==sizeof(*copy);
 if(f && fclose(f))ok=0;
 free(copy);return ok;
}
int main(int argc,char **argv){
 if(argc!=6)return 2;
 if(sodium_init()<0 || crypto_hash_sha256_statebytes()!=sizeof(crypto_hash_sha256_state))return 2;
 FILE *input=fopen(argv[3],"r");if(!input)return 2;unsigned count=0;
 unsigned long long cycle;unsigned port,buttons;
 while(fscanf(input,"%llu %u %x",&cycle,&port,&buttons)==3){
  if(count>=512 || port>1 || buttons>65535 || (count && cycle<events[count-1].cycle)){fclose(input);return 2;}
  events[count++]=(event){cycle,port,(uint16_t)buttons};
 }
 if(!feof(input)){fclose(input);return 2;}fclose(input);
 char error[256];alpha_saturn_runtime *r=alpha_saturn_create(argv[1],argv[2],error,sizeof(error));
 if(!r){fprintf(stderr,"%s\n",error);return 2;}
 if(!alpha_saturn_diagnostic_loading(r,getenv("ALPHA_SATURN_FAST_DATA")!=NULL)){alpha_saturn_destroy(r);return 2;}
 int hide_loading=getenv("ALPHA_SATURN_HIDE_LOADING")!=NULL;
 if(hide_loading && !alpha_saturn_diagnostic_hide_loading(r,1)){alpha_saturn_destroy(r);return 2;}
 int mirror=getenv("ALPHA_SATURN_CANVAS_MIRROR")!=NULL;
 const char *viewport_option=getenv("ALPHA_SATURN_VIEWPORT");viewport=viewport_option?(unsigned)strtoul(viewport_option,NULL,0):0;
 if(viewport && !alpha_saturn_screen(r,viewport)){fprintf(stderr,"%s\n",alpha_saturn_error(r));alpha_saturn_destroy(r);return 2;}
 /* Unadapted reference comparisons explicitly opt out of shipping defaults. */
 if(viewport && !alpha_saturn_diagnostic_viewport_features(r,0)){alpha_saturn_destroy(r);return 2;}
 if(getenv("ALPHA_SATURN_NATIVE_CULLING") && !alpha_saturn_diagnostic_culling(r,1)){
  fprintf(stderr,"%s\n",alpha_saturn_error(r));alpha_saturn_destroy(r);return 2;
 }
 const char *feature_option=getenv("ALPHA_SATURN_VIEWPORT_FEATURES");
 if(feature_option && !alpha_saturn_diagnostic_viewport_features(r,(unsigned)strtoul(feature_option,NULL,0))){
  fprintf(stderr,"%s\n",alpha_saturn_error(r));alpha_saturn_destroy(r);return 2;
 }
 if(mirror && !alpha_saturn_diagnostic_enable_canvas_mirror(r)){
  fprintf(stderr,"%s\n",alpha_saturn_error(r));alpha_saturn_destroy(r);return 2;
 }
 uint64_t limit=strtoull(argv[4],NULL,0),frames=0;unsigned next=0,shot=0;int ok=1;
 double maximum_hidden_step_seconds=0;
 const uint64_t marks[]={1300000000ull,1850000000ull,3000000000ull,3400000000ull,4300000000ull};
 crypto_hash_sha256_state audio;crypto_hash_sha256_init(&audio);uint64_t audio_frames=0;
 alpha_saturn_status status;alpha_saturn_get_status(r,&status);
 while(status.machine_cycles<limit){
  while(next<count && events[next].cycle<=status.machine_cycles){
   if(!alpha_saturn_pad(r,events[next].port,events[next].buttons)){ok=0;break;}++next;
  }
  alpha_saturn_loading_status before_loading;
  if(hide_loading)alpha_saturn_loading_status_get(alpha_saturn_diagnostic_machine(r),&before_loading);
  clock_t started=hide_loading?clock():0;
  if(!ok || !alpha_saturn_step(r)){ok=0;break;}
  if(hide_loading){
   alpha_saturn_loading_status after_loading;alpha_saturn_loading_status_get(alpha_saturn_diagnostic_machine(r),&after_loading);
   if(after_loading.screen_active || after_loading.fault){ok=0;break;}
   if(after_loading.hidden_fields>before_loading.hidden_fields){double seconds=(double)(clock()-started)/CLOCKS_PER_SEC;if(seconds>maximum_hidden_step_seconds)maximum_hidden_step_seconds=seconds;}
  }
  if(mirror && !alpha_saturn_diagnostic_canvas_matches(r)){ok=0;break;}
  int16_t stereo[4096];size_t n=alpha_saturn_audio(r,stereo,2048);audio_frames+=n;
  crypto_hash_sha256_update(&audio,(const unsigned char *)stereo,n*4);
  alpha_saturn_get_status(r,&status);++frames;
  if(shot<sizeof(marks)/sizeof(marks[0]) && status.machine_cycles>=marks[shot]){
   if(!capture(r,argv[5],marks[shot])){ok=0;break;}++shot;
  }
 }
 if(!ok)fprintf(stderr,"HOST_PLAY_STOP %s\n",alpha_saturn_error(r));
 alpha_saturn_get_status(r,&status);char state[65],sound[65];state_hash(alpha_saturn_diagnostic_machine(r),state);
 unsigned char digest[32];crypto_hash_sha256_final(&audio,digest);sodium_bin2hex(sound,sizeof(sound),digest,32);
#ifdef ALPHA_SATURN_REFERENCE_CPU
 const char *mode="reference";
#else
 const char *mode="native";
#endif
 alpha_saturn_viewport_status view;alpha_saturn_diagnostic_viewport(r,&view);
 if(view.features){
  printf("VIEWPORT_POLICY {\"width\":%u,\"features\":%u,\"fault\":%d,\"fault_pc\":%u,\"fault_bound\":%d,\"hits\":[",view.width,view.features,view.fault,view.fault_pc,view.fault_bound);
  for(unsigned i=0;i<ALPHA_SATURN_VIEWPORT_SITE_COUNT;++i)printf("%s%llu",i?",":"",(unsigned long long)view.hits[i]);
  printf("],\"adjusted\":[");for(unsigned i=0;i<ALPHA_SATURN_VIEWPORT_SITE_COUNT;++i)printf("%s%llu",i?",":"",(unsigned long long)view.adjusted[i]);
  printf("],\"player_hits\":[%llu,%llu],\"player_adjusted\":[%llu,%llu],\"meter_components\":[%llu,%llu],\"meter_restored\":%llu}\n",
   (unsigned long long)view.player_hits[0],(unsigned long long)view.player_hits[1],(unsigned long long)view.player_adjusted[0],(unsigned long long)view.player_adjusted[1],
   (unsigned long long)view.meter_components[0],(unsigned long long)view.meter_components[1],(unsigned long long)view.meter_restored);
 }
 alpha_saturn_loading_status loading;alpha_saturn_loading_status_get(alpha_saturn_diagnostic_machine(r),&loading);
#ifndef ALPHA_SATURN_REFERENCE_CPU
 extern uint64_t alpha_sh2_folded_idle_instructions;
 printf("IDLE_POLICY {\"folded_instructions\":%llu}\n",(unsigned long long)alpha_sh2_folded_idle_instructions);
#endif
 printf("LOADING_POLICY {\"enabled\":%u,\"requests\":%llu,\"ticks\":%llu,\"fault\":%u,\"screen_enabled\":%u,\"screen_shows\":%llu,\"screen_hides\":%llu,\"screen_returns\":%llu,\"hidden_fields\":%llu,\"host_steps\":%llu,\"maximum_hidden_step_seconds\":%.6f}\n",loading.enabled,(unsigned long long)loading.requests,(unsigned long long)loading.ticks,loading.fault,loading.screen_enabled,(unsigned long long)loading.screen_shows,(unsigned long long)loading.screen_hides,(unsigned long long)loading.screen_returns,(unsigned long long)loading.hidden_fields,(unsigned long long)frames,maximum_hidden_step_seconds);
 printf("{\"ok\":%s,\"mode\":\"%s\",\"fields\":%llu,\"cycles\":%llu,\"main_pc\":%u,\"sound_pc\":%u,\"compiled_main\":%llu,\"compiled_sound\":%llu,\"state_sha256\":\"%s\",\"audio_frames\":%llu,\"audio_sha256\":\"%s\",\"captures\":%u}\n",
  ok?"true":"false",mode,(unsigned long long)status.fields,(unsigned long long)status.machine_cycles,status.master_pc,status.sound_pc,
  (unsigned long long)status.compiled_main,(unsigned long long)status.compiled_sound,state,(unsigned long long)audio_frames,sound,shot);
 alpha_saturn_destroy(r);return ok?0:1;
}
