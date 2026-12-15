/* Developer-only field-cost measurements over the fresh native arcade replay. */
#include "runtime.h"
#include "runtime_diagnostics.h"
#include "saturn.h"
#include <sodium.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../tools/saturn_state_digest.h"
typedef struct {unsigned long long cycle;unsigned p1,p2;} input;
typedef struct {double step,render,audio,total;} sample;
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
static int compare(const void *a,const void *b){double x=*(const double*)a,y=*(const double*)b;return(x>y)-(x<y);}
static void metric(const char *name,const sample *rows,unsigned count,unsigned column){
 double *sorted=malloc(count*sizeof(double)),sum=0,max=0;if(!sorted)exit(2);
 for(unsigned i=0;i<count;++i){double v=column==0?rows[i].step:column==1?rows[i].render:column==2?rows[i].audio:rows[i].total;sorted[i]=v;sum+=v;if(v>max)max=v;}
 qsort(sorted,count,sizeof(double),compare);
 printf("\"%s\":{\"mean_ms\":%.6f,\"p50_ms\":%.6f,\"p95_ms\":%.6f,\"p99_ms\":%.6f,\"max_ms\":%.6f}",name,sum*1000/count,sorted[count/2]*1000,sorted[(count-1)*95/100]*1000,sorted[(count-1)*99/100]*1000,max*1000);free(sorted);
}
int main(int argc,char **argv){
 if(argc!=5||sodium_init()<0)return 2;
 input events[256];unsigned count=0,next=0;FILE *f=fopen(argv[2],"r");if(!f)return 2;
 while(count<256&&fscanf(f,"%llu %x %x",&events[count].cycle,&events[count].p1,&events[count].p2)==3)++count;
 if(!feof(f)){fclose(f);return 2;}fclose(f);
 char error[256];alpha_saturn_runtime *r=alpha_saturn_create(argv[1],NULL,error,sizeof(error));if(!r){fprintf(stderr,"%s\n",error);return 1;}
 if(!alpha_saturn_screen(r,512))return 1;
 sample rows[10000],battle[10000];unsigned frames=0,combat=0;uint32_t pixels[512*224];int16_t audio[4096];unsigned long long audio_frames=0;
 crypto_hash_sha256_state sound_hash;crypto_hash_sha256_init(&sound_hash);
 unsigned long long stop=strtoull(argv[3],NULL,0);alpha_saturn_status status={0};int ok=1,w=0,h=0;unsigned pads[2]={0,0};double started=now();
 while(ok&&status.machine_cycles<stop&&frames<10000){
  while(next<count&&events[next].cycle<=status.machine_cycles){pads[0]=events[next].p1;pads[1]=events[next].p2;++next;}
  ok=alpha_saturn_pad(r,0,pads[0])&&alpha_saturn_pad(r,1,pads[1]);if(!ok)break;
  double begin=now();ok=alpha_saturn_step(r);double step=now();if(!ok)break;
  ok=alpha_saturn_frame(r,pixels,512*224,&w,&h);double render=now();if(!ok)break;
  size_t n;while((n=alpha_saturn_audio(r,audio,2048))){audio_frames+=n;crypto_hash_sha256_update(&sound_hash,(const unsigned char*)audio,n*4);}double end=now();
  rows[frames++]=(sample){step-begin,render-step,end-render,end-begin};
  alpha_saturn_viewport_status view;alpha_saturn_diagnostic_viewport(r,&view);
  if(view.player_hits[0]&&view.player_hits[1])battle[combat++]=rows[frames-1];
  alpha_saturn_get_status(r,&status);
 }
 double elapsed=now()-started;unsigned char hash[32];char hex[65];crypto_hash_sha256(hash,(const unsigned char*)pixels,(unsigned long long)w*h*4);sodium_bin2hex(hex,sizeof(hex),hash,sizeof(hash));
 char state[65],sound[65];state_hash(alpha_saturn_diagnostic_machine(r),state);crypto_hash_sha256_final(&sound_hash,hash);sodium_bin2hex(sound,sizeof(sound),hash,sizeof(hash));
 if(!ok)fprintf(stderr,"%s\n",alpha_saturn_error(r));
 if(ok&&png_write(argv[4],pixels,w,h))ok=0;
 printf("{\"passed\":%s,\"fields\":%llu,\"cycles\":%llu,\"presentable_frames\":%u,\"combat_frames\":%u,\"elapsed_seconds\":%.6f,\"audio_frames\":%llu,\"audio_sha256\":\"%s\",\"state_sha256\":\"%s\",\"canvas_sha256\":\"%s\",\"all_frames\":{",ok?"true":"false",(unsigned long long)status.fields,(unsigned long long)status.machine_cycles,frames,combat,elapsed,audio_frames,sound,state,hex);
 if(frames)for(unsigned c=0;c<4;++c){if(c)putchar(',');metric((const char*[]){"native_step","composition","audio_drain","total"}[c],rows,frames,c);}
 printf("},\"combat\":{");if(combat)for(unsigned c=0;c<4;++c){if(c)putchar(',');metric((const char*[]){"native_step","composition","audio_drain","total"}[c],battle,combat,c);}puts("}}");
 alpha_saturn_destroy(r);return ok&&combat?0:1;
}
