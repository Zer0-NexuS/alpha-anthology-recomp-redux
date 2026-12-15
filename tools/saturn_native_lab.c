/* Developer-only, Linux copy-on-write trials from one paused native match.
 * No generic CPU decoder, runtime translator, or resumable fixture is used. */
#include "runtime.h"
#include "runtime_diagnostics.h"
#include "saturn.h"
#include "loading.h"
#include "viewport.h"
#include <sodium.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <errno.h>
#include "saturn_state_digest.h"
typedef struct {uint64_t cycle;unsigned port;uint16_t buttons;} event;
static event events[512];
static const char *disc_path;
static crypto_hash_sha256_state trial_audio;
static uint64_t trial_audio_frames;
static int trial_audio_active;
static void begin_audio(void){crypto_hash_sha256_init(&trial_audio);trial_audio_frames=0;trial_audio_active=1;}
static void digest(const void *data,size_t n,char hex[65]){
 unsigned char h[32];crypto_hash_sha256(h,data,n);sodium_bin2hex(hex,65,h,32);
}
static void status(alpha_saturn_runtime *r,const char *tag){
 alpha_saturn_status s;alpha_saturn_get_status(r,&s);
 const saturn *m=alpha_saturn_diagnostic_machine(r);char h[65],l[65],c[65];
 digest(m->wram_h,sizeof(m->wram_h),h);digest(m->wram_l,sizeof(m->wram_l),l);digest(m->alpha_dram4,sizeof(m->alpha_dram4),c);
 printf("%s {\"fields\":%llu,\"cycles\":%llu,\"main_pc\":%u,\"compiled_main\":%llu,\"compiled_sound\":%llu,\"high_sha256\":\"%s\",\"low_sha256\":\"%s\",\"cart_sha256\":\"%s\",\"halted\":%d}\n",tag,
  (unsigned long long)s.fields,(unsigned long long)s.machine_cycles,s.master_pc,
  (unsigned long long)s.compiled_main,(unsigned long long)s.compiled_sound,h,l,c,s.halted);
 alpha_saturn_viewport_status v;alpha_saturn_diagnostic_viewport(r,&v);
 printf("POLICY {\"width\":%u,\"features\":%u,\"fault\":%d,\"fault_pc\":%u,\"player_hits\":[%llu,%llu],\"player_adjusted\":[%llu,%llu]}\n",v.width,v.features,v.fault,v.fault_pc,
  (unsigned long long)v.player_hits[0],(unsigned long long)v.player_hits[1],(unsigned long long)v.player_adjusted[0],(unsigned long long)v.player_adjusted[1]);
 printf("METERS {\"left\":%llu,\"right\":%llu,\"restored\":%llu}\n",(unsigned long long)v.meter_components[0],(unsigned long long)v.meter_components[1],(unsigned long long)v.meter_restored);
 uint64_t produced,matched,roles[10];alpha_saturn_viewport_hud_stats(m,&produced,&matched,roles);
 printf("HUD {\"produced\":%llu,\"matched\":%llu,\"roles\":[",(unsigned long long)produced,(unsigned long long)matched);
 for(unsigned n=0;n<10;++n){printf("%s%llu",n?",":"",(unsigned long long)roles[n]);}
 puts("]}");
 alpha_saturn_loading_status loading;alpha_saturn_loading_status_get(m,&loading);
 printf("LOADING {\"enabled\":%u,\"requests\":%llu,\"ticks\":%llu,\"fault\":%u}\n",loading.enabled,(unsigned long long)loading.requests,(unsigned long long)loading.ticks,loading.fault);
 if(trial_audio_active){crypto_hash_sha256_state copy=trial_audio;unsigned char hash[32];char hex[65];crypto_hash_sha256_final(&copy,hash);sodium_bin2hex(hex,sizeof(hex),hash,sizeof(hash));printf("AUDIO {\"frames\":%llu,\"sha256\":\"%s\"}\n",(unsigned long long)trial_audio_frames,hex);}
}
static int file(const char *prefix,const char *suffix,const void *data,size_t n){
 char path[1024];if(snprintf(path,sizeof(path),"%s%s",prefix,suffix)>=(int)sizeof(path))return 0;
 FILE *f=fopen(path,"wb");if(!f)return 0;int ok=fwrite(data,1,n,f)==n;if(fclose(f))ok=0;return ok;
}
static int dump(alpha_saturn_runtime *r,const char *prefix,int full){
 const saturn *s=alpha_saturn_diagnostic_machine(r);
 if(full&&(!file(prefix,".high.bin",s->wram_h,sizeof(s->wram_h))||!file(prefix,".low.bin",s->wram_l,sizeof(s->wram_l))||
    !file(prefix,".cart.bin",s->alpha_dram4,sizeof(s->alpha_dram4))))return 0;
 int ok=1;
 if(full){
 saturn *copy=malloc(sizeof(*copy));if(!copy)return 0;memcpy(copy,s,sizeof(*copy));
 copy->master.sys=NULL;copy->master.fault=NULL;copy->master.if_page=NULL;
 copy->slave.sys=NULL;copy->slave.fault=NULL;copy->slave.if_page=NULL;copy->sound_cpu.sys=NULL;copy->cur=NULL;
 copy->cd.disc=NULL;copy->cd.iso=NULL;copy->cd.xfer=NULL;copy->cd.part=NULL;copy->cd.part_fad=NULL;
 copy->vdp1_fb_override=NULL;copy->vdp1_mesh_override=NULL;
 ok=file(prefix,".render.bin",copy,sizeof(*copy));free(copy);
 }
 uint32_t *pixels=malloc(704u*512u*4u);int w,h;char path[1024];if(!pixels)return 0;
 if(!alpha_saturn_frame(r,pixels,704u*512u,&w,&h))ok=0;
 else{snprintf(path,sizeof(path),"%s.png",prefix);if(png_write(path,pixels,w,h))ok=0;}
 if(!alpha_saturn_source_frame(r,pixels,704u*512u,&w,&h))ok=0;
 else{snprintf(path,sizeof(path),"%s.source.png",prefix);if(png_write(path,pixels,w,h))ok=0;}
 free(pixels);
 alpha_saturn_status st;alpha_saturn_get_status(r,&st);alpha_saturn_viewport_status v;alpha_saturn_diagnostic_viewport(r,&v);
 snprintf(path,sizeof(path),"%s.status.json",prefix);FILE *report=fopen(path,"w");
 if(!report)ok=0;
 else{
  char state[65];state_hash(s,state);
  fprintf(report,"{\"state_sha256\":\"%s\",\"capture_ok\":%s,\"fields\":%llu,\"cycles\":%llu,\"main_pc\":%u,\"compiled_main\":%llu,\"compiled_sound\":%llu,\"halted\":%d,\"viewport\":{\"width\":%u,\"features\":%u,\"fault\":%d,\"fault_pc\":%u,\"player_hits\":[%llu,%llu],\"player_adjusted\":[%llu,%llu],\"meter_components\":[%llu,%llu],\"meter_restored\":%llu}}\n",state,
   ok?"true":"false",(unsigned long long)st.fields,(unsigned long long)st.machine_cycles,st.master_pc,
   (unsigned long long)st.compiled_main,(unsigned long long)st.compiled_sound,st.halted,v.width,v.features,v.fault,v.fault_pc,
   (unsigned long long)v.player_hits[0],(unsigned long long)v.player_hits[1],(unsigned long long)v.player_adjusted[0],(unsigned long long)v.player_adjusted[1],
   (unsigned long long)v.meter_components[0],(unsigned long long)v.meter_components[1],(unsigned long long)v.meter_restored);
  if(fclose(report))ok=0;
 }
 return ok;
}
static int advance(alpha_saturn_runtime *r,unsigned frames,unsigned p1,unsigned p2){
 if(!alpha_saturn_pad(r,0,p1)||!alpha_saturn_pad(r,1,p2))return 0;
 for(unsigned i=0;i<frames;++i){
  if(!alpha_saturn_step(r))return 0;
  int16_t stereo[4096];size_t samples=alpha_saturn_audio(r,stereo,2048);
  if(trial_audio_active){crypto_hash_sha256_update(&trial_audio,(const unsigned char*)stereo,samples*4);trial_audio_frames+=samples;}
 }
 return 1;
}
static int sequence(alpha_saturn_runtime *r,const char *path){
 FILE *input=fopen(path,"r");if(!input)return 0;unsigned frames,p1,p2,total=0,rows=0;int ok=1;
 while(fscanf(input,"%u %x %x",&frames,&p1,&p2)==3){
  if(++rows>256||frames>3600||total+frames>10800||p1>65535||p2>65535||(p1&0x700u)||(p2&0x700u)){ok=0;break;}
  total+=frames;if(!advance(r,frames,p1,p2)){ok=0;break;}
 }
 if(!feof(input))ok=0;
 fclose(input);return ok&&rows;
}
static unsigned char *memory(saturn *s,unsigned address,unsigned size){
 unsigned a=address&0x07ffffffu;
 if(a>=0x06000000u&&a<0x06100000u&&size<=0x06100000u-a)return s->wram_h+(a&0xfffffu);
 if(a>=0x00200000u&&a<0x00300000u&&size<=0x00300000u-a)return s->wram_l+(a&0xfffffu);
 if(a>=0x02400000u&&a<0x02800000u&&size<=0x02800000u-a)return s->alpha_dram4+(a-0x02400000u);
 return NULL;
}
int main(int argc,char **argv){
 if(argc!=5||sodium_init()<0)return 2;
 setvbuf(stdout,NULL,_IOLBF,0);disc_path=argv[1];
 FILE *input=fopen(argv[3],"r");if(!input)return 2;unsigned count=0,next=0;
 unsigned long long cycle;unsigned port,buttons;
 while(fscanf(input,"%llu %u %x",&cycle,&port,&buttons)==3){
  if(count>=512||port>1||buttons>65535||(count&&cycle<events[count-1].cycle)){fclose(input);return 2;}
  events[count++]=(event){cycle,port,(uint16_t)buttons};
 }
 if(!feof(input)){fclose(input);return 2;}fclose(input);
 char error[256];alpha_saturn_runtime *r=alpha_saturn_create(argv[1],argv[2],error,sizeof(error));
 if(!r){fprintf(stderr,"%s\n",error);return 2;}
 const char *width=getenv("ALPHA_SATURN_LAB_WIDTH");unsigned screen_width=width?(unsigned)strtoul(width,NULL,0):512;
 if(!alpha_saturn_screen(r,screen_width)||!alpha_saturn_diagnostic_culling(r,1))return 2;
 const char *features=getenv("ALPHA_SATURN_LAB_FEATURES");
 if(features && !alpha_saturn_diagnostic_viewport_features(r,(unsigned)strtoul(features,NULL,0)))return 2;
 if(!alpha_saturn_diagnostic_loading(r,getenv("ALPHA_SATURN_FAST_DATA")!=NULL))return 2;
 uint64_t limit=strtoull(argv[4],NULL,0),progress=1000000000ull;
 alpha_saturn_status st;alpha_saturn_get_status(r,&st);int ok=1;
 while(st.machine_cycles<limit){
  while(next<count&&events[next].cycle<=st.machine_cycles){
   if(!alpha_saturn_pad(r,events[next].port,events[next].buttons)){ok=0;break;}++next;
  }
  if(!ok||!alpha_saturn_step(r)){ok=0;break;}
  int16_t stereo[4096];alpha_saturn_audio(r,stereo,2048);alpha_saturn_get_status(r,&st);
  if(st.machine_cycles>=progress){printf("BOOT cycles=%llu\n",(unsigned long long)st.machine_cycles);progress+=1000000000ull;}
 }
 if(!ok){fprintf(stderr,"BOOT_STOP %s\n",alpha_saturn_error(r));return 1;}
 status(r,"READY");char line[2048];
 while(fgets(line,sizeof(line),stdin)){
  char cmd[32],prefix[768];unsigned frames,p1,p2,lo=0,hi=0;
  if(sscanf(line,"%31s",cmd)!=1)continue;
  if(!strcmp(cmd,"quit"))break;
  if(!strcmp(cmd,"status")){status(r,"STATUS");continue;}
  unsigned flags;
  if(!strcmp(cmd,"features")&&sscanf(line,"%*s %u",&flags)==1){printf("FEATURES ok=%d\n",alpha_saturn_diagnostic_viewport_features(r,flags));continue;}
  if(!strcmp(cmd,"dump")&&sscanf(line,"%*s %767s",prefix)==1){printf("DUMP ok=%d prefix=%s\n",dump(r,prefix,1),prefix);continue;}
  char sequence_path[768];
  if((!strcmp(cmd,"probe")||!strcmp(cmd,"sequence"))&&sscanf(line,"%*s %767s %767s",sequence_path,prefix)==2){
   int full=!strcmp(cmd,"sequence");fflush(stdout);fflush(stderr);pid_t pid=fork();
   if(pid<0){perror("fork");continue;}
   if(!pid){
    int good=alpha_saturn_diagnostic_child_disc(r,disc_path);
#ifdef ALPHA_SATURN_REFERENCE_CPU
    if(good){extern void alpha_saturn_code_trace_child(const char *);extern void alpha_saturn_sound_trace_child(const char *);alpha_saturn_code_trace_child(prefix);alpha_saturn_sound_trace_child(prefix);}
#endif
    begin_audio();if(good)good=sequence(r,sequence_path);
    if(!good)fprintf(stderr,"TRIAL_STOP %s\n",alpha_saturn_error(r));
    if(!dump(r,prefix,full))good=0;
    status(r,"TRIAL");printf("RESULT ok=%d prefix=%s\n",good,prefix);fflush(stdout);fflush(stderr);_exit(good?0:1);
   }
   int result;pid_t waited;do{waited=waitpid(pid,&result,0);}while(waited<0&&errno==EINTR);
   if(waited<0)perror("waitpid");else printf("CHILD exit=%d\n",WIFEXITED(result)?WEXITSTATUS(result):-1);status(r,"PARENT");continue;
  }
  unsigned a,n,value;
  if(!strcmp(cmd,"peek")&&sscanf(line,"%*s %x %u",&a,&n)==2&&n>0&&n<=256){
   unsigned char *p=memory((saturn *)alpha_saturn_diagnostic_machine(r),a,n);
   if(!p){puts("ERROR memory range");continue;}printf("PEEK %08x",a);for(unsigned i=0;i<n;++i)printf(" %02x",p[i]);puts("");continue;
  }
  if(!strcmp(cmd,"poke")&&sscanf(line,"%*s %x %u %x",&a,&n,&value)==3&&(n==1||n==2||n==4)){
   unsigned char *p=memory((saturn *)alpha_saturn_diagnostic_machine(r),a,n);
   if(!p){puts("ERROR memory range");continue;}for(unsigned i=0;i<n;++i)p[i]=(unsigned char)(value>>(8*(n-i-1)));
   puts("POKE ok=1 (diagnostic RAM modification)");continue;
  }
  if((!strcmp(cmd,"trial")||!strcmp(cmd,"step"))&&sscanf(line,"%*s %u %x %x %767s %x %x",&frames,&p1,&p2,prefix,&lo,&hi)>=4&&
    frames<=3600&&p1<=65535&&p2<=65535&&!(p1&0x700u)&&!(p2&0x700u)){
   int child=!strcmp(cmd,"trial");pid_t pid=0;
   if(child){fflush(stdout);fflush(stderr);pid=fork();if(pid<0){perror("fork");continue;}}
   if(!pid){
    int good=!child||alpha_saturn_diagnostic_child_disc(r,disc_path);
#ifdef ALPHA_SATURN_REFERENCE_CPU
    if(child&&good){
     extern void alpha_saturn_code_trace_child(const char *);
     extern void alpha_saturn_sound_trace_child(const char *);
     alpha_saturn_code_trace_child(prefix);alpha_saturn_sound_trace_child(prefix);
    }
#endif
    saturn *s=(saturn *)alpha_saturn_diagnostic_machine(r);s->wrange_lo=lo;s->wrange_hi=hi;s->nwrlog=0;
    begin_audio();if(good)good=advance(r,frames,p1,p2);
    if(!good)fprintf(stderr,"TRIAL_STOP %s\n",alpha_saturn_error(r));
    if(!dump(r,prefix,1))good=0;
    status(r,child?"TRIAL":"STEP");printf("RESULT ok=%d prefix=%s\n",good,prefix);fflush(stdout);fflush(stderr);
    if(child)_exit(good?0:1);
   }else{
    int result;pid_t waited;do{waited=waitpid(pid,&result,0);}while(waited<0&&errno==EINTR);
    if(waited<0)perror("waitpid");else printf("CHILD exit=%d\n",WIFEXITED(result)?WEXITSTATUS(result):-1);status(r,"PARENT");
   }
   continue;
  }
  puts("ERROR commands: status | dump prefix | trial/step fields p1hex p2hex prefix [watchLoHex watchHiHex] | peek addressHex bytes | poke addressHex bytes valueHex | quit");
 }
 alpha_saturn_destroy(r);return 0;
}
