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
#include "disc.h"
#include "retail_stage_view.h"
#ifdef ALPHA_SATURN_QA_CAPTURE
extern int alpha_saturn_qa_configure(alpha_saturn_runtime *);
extern int alpha_saturn_qa_step(alpha_saturn_runtime *);
#define alpha_saturn_step alpha_saturn_qa_step
#endif
typedef struct {uint64_t cycle;unsigned port;uint16_t buttons;} event;
static event events[512];
static const char *disc_path;
static int dev_stage=-1;
static crypto_hash_sha256_state trial_audio;
static uint64_t trial_audio_frames;
static int trial_audio_active;
static const char *tour_prefix;
static FILE *tour_audio,*tour_trace;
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
 if(dev_stage>=0){
  const iso_fs *fs=(const iso_fs *)s->cd.iso;char wanted[32];snprintf(wanted,sizeof(wanted),"/STG%02X.Z",dev_stage);const iso_entry *entry=NULL;
  for(int i=0;fs&&i<fs->nentries;++i)if(!strcmp(fs->entries[i].path,wanted)){entry=&fs->entries[i];break;}
  unsigned char sector[2048];track_mode mode;
  if(!entry||disc_read_sector((disc *)s->cd.disc,entry->lba,sector,&mode)||memcmp(s->wram_h+0xb0000,sector,64))ok=0;
  printf("STAGE_MODULE capture=%s requested=%s original_bytes_match=%d fingerprint=%08x\n",prefix,wanted,ok,alpha_saturn_stage_fingerprint(s));
 }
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
  if(dev_stage>=0){saturn *m=(saturn *)alpha_saturn_diagnostic_machine(r);m->wram_h[0x5da95]=(unsigned char)dev_stage;}
  if(!alpha_saturn_step(r))return 0;
  int16_t stereo[4096];size_t samples=alpha_saturn_audio(r,stereo,2048);
  if(trial_audio_active){crypto_hash_sha256_update(&trial_audio,(const unsigned char*)stereo,samples*4);trial_audio_frames+=samples;}
  if(tour_audio&&fwrite(stereo,4,samples,tour_audio)!=samples)return 0;
  if(tour_trace){
   const saturn *s=alpha_saturn_diagnostic_machine(r);uint64_t energy=0;unsigned peak=0;
   for(size_t n=0;n<samples*2;++n){unsigned v=(unsigned)abs((int)stereo[n]);if(v>peak)peak=v;energy+=(uint64_t)v*v;}
   uint32_t stage=2166136261u;for(unsigned n=0;n<64;++n)stage=(stage^s->wram_h[0xb0000u+n])*16777619u;
   fprintf(tour_trace,"%llu,%u,%u,%u,%u,%08x,%zu,%u,%llu,%d,%d,%d,%d\n",(unsigned long long)s->frames,s->wram_h[0x5da75],s->wram_h[0x5da79],s->wram_h[0x5da7d],s->wram_h[0x5da81],stage,samples,peak,(unsigned long long)energy,s->scsp_slot[14].active,s->scsp_slot[15].active,s->scsp_slot[14].output,s->scsp_slot[15].output);
  }
 }
 return 1;
}
static int autofight(alpha_saturn_runtime *r,unsigned frames,unsigned loser){
 unsigned previous=~0u,stage_previous=~0u;
 for(unsigned field=0;field<frames;++field){
  saturn *s=(saturn *)alpha_saturn_diagnostic_machine(r);unsigned pads[2]={0,0};
  unsigned scene=((unsigned)s->wram_h[0x5da75]<<24)|((unsigned)s->wram_h[0x5da79]<<16)|((unsigned)s->wram_h[0x5da7d]<<8)|s->wram_h[0x5da81];
  uint32_t stage=2166136261u;for(unsigned n=0;n<64;++n)stage=(stage^s->wram_h[0xb0000u+n])*16777619u;
  int active=s->wram_h[0x5da75]==1&&s->wram_h[0x5da79]==2&&s->wram_h[0x5da7d]==3&&s->wram_h[0x5da81]==3;
  if(scene!=previous||(active&&stage_previous!=stage)){
   printf("AUTOFIGHT field=%llu scene=%08x stage=%08x loser=%u life_assist=true\n",(unsigned long long)s->frames,scene,stage,loser);
   if(tour_prefix&&(active||s->wram_h[0x5da79]==3||s->wram_h[0x5da7d]==4)){char name[1024];snprintf(name,sizeof(name),"%s-field-%llu",tour_prefix,(unsigned long long)s->frames);if(!dump(r,name,0))return 0;}
   previous=scene;if(active)stage_previous=stage;
  }
  if(active){
   for(unsigned side=0;side<2;++side){unsigned at=(side?0x5dfec:0x5dbe4)+0x60;int life=(int16_t)((unsigned)s->wram_h[at]<<8|s->wram_h[at+1]);
    if(life>0&&(side!=loser||life>1)){s->wram_h[at]=0;s->wram_h[at+1]=side==loser?1:144;}}
   unsigned attacker=1-loser,base=attacker?0x5dffc:0x5dbf4,other_base=attacker?0x5dbf4:0x5dffc;
   int x=(int16_t)((unsigned)s->wram_h[base]<<8|s->wram_h[base+1]),other=(int16_t)((unsigned)s->wram_h[other_base]<<8|s->wram_h[other_base+1]);pads[attacker]=(x<other?128:64)|(field%24<4?4:0);
  }else if(field%30<4)pads[0]=pads[1]=s->wram_h[0x5da79]==3?8:4;
  if(!advance(r,1,pads[0],pads[1]))return 0;
 }
 return 1;
}
static int sequence(alpha_saturn_runtime *r,const char *path){
 FILE *input=fopen(path,"r");if(!input)return 0;unsigned frames,p1,p2,total=0,rows=0;int ok=1;
 char line[256],label[32];
 while(fgets(line,sizeof(line),input)){
  if(line[0]=='#'||line[0]=='\n')continue;
  int fields=sscanf(line,"%u %x %x %31s",&frames,&p1,&p2,label);
  if(fields<3){ok=0;break;}
  if(++rows>256||frames>3600||total+frames>10800||p1>65535||p2>65535||(p1&0x700u)||(p2&0x700u)){ok=0;break;}
  total+=frames;if(!advance(r,frames,p1,p2)){ok=0;break;}
  if(tour_prefix&&fields==4){
   for(unsigned n=0;label[n];++n)if(!((label[n]>='a'&&label[n]<='z')||(label[n]>='0'&&label[n]<='9')||label[n]=='-'||label[n]=='_')){ok=0;break;}
   char path[1024];if(!ok||snprintf(path,sizeof(path),"%s-%s",tour_prefix,label)>=(int)sizeof(path)||!dump(r,path,0)){ok=0;break;}
  }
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
 char error[256];alpha_saturn_runtime_options options={0};options.translation_path=getenv("ALPHA_TRANSLATION_PACK");options.translation_verification_cache=getenv("ALPHA_TRANSLATION_CACHE");
 alpha_saturn_runtime *r=alpha_saturn_create_with_options(argv[1],argv[2],&options,error,sizeof(error));
 if(!r){fprintf(stderr,"%s\n",error);return 2;}
 const char *width=getenv("ALPHA_SATURN_LAB_WIDTH");unsigned screen_width=width?(unsigned)strtoul(width,NULL,0):512;
 if(!alpha_saturn_screen(r,screen_width)||!alpha_saturn_diagnostic_culling(r,1))return 2;
#ifdef ALPHA_SATURN_QA_CAPTURE
 if(!alpha_saturn_qa_configure(r))return 2;
#endif
 const char *features=getenv("ALPHA_SATURN_LAB_FEATURES");
 if(features && !alpha_saturn_diagnostic_viewport_features(r,(unsigned)strtoul(features,NULL,0)))return 2;
 if(!alpha_saturn_diagnostic_loading(r,getenv("ALPHA_SATURN_FAST_DATA")!=NULL))return 2;
 uint64_t limit=strtoull(argv[4],NULL,0),progress=1000000000ull;
 alpha_saturn_status st;alpha_saturn_get_status(r,&st);int ok=1,failures=0;
 while(st.machine_cycles<limit){
  while(next<count&&events[next].cycle<=st.machine_cycles){
   if(!alpha_saturn_pad(r,events[next].port,events[next].buttons)){ok=0;break;}++next;
  }
  if(!ok||!alpha_saturn_step(r)){ok=0;break;}
  int16_t stereo[4096];alpha_saturn_audio(r,stereo,2048);alpha_saturn_get_status(r,&st);
  if(st.machine_cycles>=progress){printf("BOOT cycles=%llu\n",(unsigned long long)st.machine_cycles);progress+=1000000000ull;}
 }
 if(!ok){fprintf(stderr,"BOOT_STOP %s\n",alpha_saturn_error(r));return 1;}
 status(r,"READY");char line[2048];unsigned parallel=1,children=0;const char *parallel_text=getenv("ALPHA_SATURN_LAB_PARALLEL");if(parallel_text){parallel=(unsigned)strtoul(parallel_text,NULL,10);if(parallel<1||parallel>4)return 2;}
 while(fgets(line,sizeof(line),stdin)){
  char cmd[32],prefix[768];unsigned frames,p1,p2,lo=0,hi=0;
  if(sscanf(line,"%31s",cmd)!=1)continue;
  if(!strcmp(cmd,"quit"))break;
  if(!strcmp(cmd,"status")){status(r,"STATUS");continue;}
  unsigned requested_stage;
  if(!strcmp(cmd,"stage")&&sscanf(line,"%*s %x",&requested_stage)==1&&requested_stage<=0x2d){dev_stage=(int)requested_stage;printf("STAGE fixture=%02x original_loader=true\n",requested_stage);continue;}
  if(!strcmp(cmd,"stage")&&strstr(line,"off")){dev_stage=-1;puts("STAGE fixture=off");continue;}
  unsigned requested_width;
  if(!strcmp(cmd,"screen")&&sscanf(line,"%*s %u",&requested_width)==1){printf("SCREEN ok=%d\n",alpha_saturn_screen(r,requested_width)&&alpha_saturn_diagnostic_viewport_features(r,requested_width==512?7:0));continue;}
  unsigned flags;
  if(!strcmp(cmd,"features")&&sscanf(line,"%*s %u",&flags)==1){printf("FEATURES ok=%d\n",alpha_saturn_diagnostic_viewport_features(r,flags));continue;}
  if(!strcmp(cmd,"dump")&&sscanf(line,"%*s %767s",prefix)==1){printf("DUMP ok=%d prefix=%s\n",dump(r,prefix,1),prefix);continue;}
  char sequence_path[768];unsigned fight_frames=0,fight_loser=0;
  int fight=!strcmp(cmd,"autofight")&&sscanf(line,"%*s %u %u %767s",&fight_frames,&fight_loser,prefix)==3&&fight_frames<=30000&&fight_loser<=1;
  if(fight||((!strcmp(cmd,"probe")||!strcmp(cmd,"sequence")||!strcmp(cmd,"tour"))&&sscanf(line,"%*s %767s %767s",sequence_path,prefix)==2)){
   int full=!strcmp(cmd,"sequence");fflush(stdout);fflush(stderr);pid_t pid=fork();
   if(pid<0){perror("fork");continue;}
   if(!pid){
    int good=alpha_saturn_diagnostic_child_disc(r,disc_path);
#ifdef ALPHA_SATURN_REFERENCE_CPU
    if(good){extern void alpha_saturn_code_trace_child(const char *);extern void alpha_saturn_sound_trace_child(const char *);alpha_saturn_code_trace_child(prefix);alpha_saturn_sound_trace_child(prefix);}
#endif
    if(fight||!strcmp(cmd,"tour")){
     char path[1024];tour_prefix=prefix;snprintf(path,sizeof(path),"%s-audio.s16",prefix);tour_audio=fopen(path,"wb");
     snprintf(path,sizeof(path),"%s-fields.csv",prefix);tour_trace=fopen(path,"w");
     if(!tour_audio||!tour_trace)good=0;
     else fputs("field,main,sub,part,phase,stage_fingerprint,samples,peak,energy,music14_active,music15_active,music14_output,music15_output\n",tour_trace);
    }
    begin_audio();if(good)good=fight?autofight(r,fight_frames,fight_loser):sequence(r,sequence_path);
    if(tour_audio&&fclose(tour_audio))good=0;if(tour_trace&&fclose(tour_trace))good=0;tour_audio=tour_trace=NULL;
    if(!good){++failures;fprintf(stderr,"TRIAL_STOP %s\n",alpha_saturn_error(r));}
    if(!dump(r,prefix,full))good=0;
    status(r,"TRIAL");printf("RESULT ok=%d prefix=%s\n",good,prefix);fflush(stdout);fflush(stderr);_exit(good?0:1);
   }
   ++children;if(parallel>1&&children<parallel)continue;
   int result;pid_t waited;do{waited=waitpid(parallel>1?-1:pid,&result,0);}while(waited<0&&errno==EINTR);if(waited>0){--children;if(!WIFEXITED(result)||WEXITSTATUS(result))++failures;}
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
    if(!good){++failures;fprintf(stderr,"TRIAL_STOP %s\n",alpha_saturn_error(r));}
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
 while(children){int result;pid_t waited;do{waited=waitpid(-1,&result,0);}while(waited<0&&errno==EINTR);if(waited<0){perror("waitpid");break;}--children;if(!WIFEXITED(result)||WEXITSTATUS(result))++failures;printf("CHILD exit=%d\n",WIFEXITED(result)?WEXITSTATUS(result):-1);}
 alpha_saturn_destroy(r);return failures?1:0;
}
