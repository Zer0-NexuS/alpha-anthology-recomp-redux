/* Development-only scheduler sampling while the original loading UI is active.
 * This object and its optional native-core call are never linked in releases. */
#include "loading.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
typedef struct {uint64_t key,cycles,calls;} sample;
static sample samples[65536];
static int registered;
static void finish(void){
 const char *path=getenv("ALPHA_SATURN_LOADING_PROFILE");if(!path)return;
 FILE *f=fopen(path,"w");if(!f){perror("loading profile");return;}
 fputs("core,pc,scheduler_cycles,calls\n",f);
 for(unsigned i=0;i<65536;++i)if(samples[i].key){uint64_t key=samples[i].key-1;
  fprintf(f,"%u,%08x,%llu,%llu\n",(unsigned)(key>>32),(unsigned)key,(unsigned long long)samples[i].cycles,(unsigned long long)samples[i].calls);}
 fclose(f);
}
void alpha_saturn_loading_profile(sh2 *cpu,uint64_t cycles){
 alpha_saturn_loading_status loading;alpha_saturn_loading_status_get(cpu->sys,&loading);
 if(!loading.screen_active)return;
 if(!registered){atexit(finish);registered=1;}
 uint64_t key=(((uint64_t)cpu->is_slave<<32)|(cpu->pc&0x07ffffffu))+1;
 unsigned slot=(unsigned)((key*UINT64_C(11400714819323198485))>>48);
 for(unsigned count=0;count<65536;++count){
  sample *s=&samples[slot];if(!s->key || s->key==key){s->key=key;s->cycles+=cycles;++s->calls;return;}
  slot=(slot+1)&65535u;
 }
 fprintf(stderr,"Loading sample table full\n");exit(94);
}
