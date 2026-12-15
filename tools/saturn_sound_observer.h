/* Development-only read observer for the original 68000 sound execution.
 * Reads only mapped sound RAM, with no guest clock/state changes.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "saturn.h"
typedef struct { uint32_t pc; uint8_t bytes[10]; uint8_t used; } alpha_sound_seen;
typedef struct { uint32_t pc; uint8_t bytes[10]; uint8_t length; } alpha_sound_fetch_seen;
static struct {
 FILE *out;alpha_sound_fetch_seen *seen;int initialized,active;
 uint32_t pc;uint64_t cycles;unsigned length,count;uint8_t bytes[10];
} alpha_sound_fetch;
/* Only disposable reference children use this new independent trace stream. */
void alpha_saturn_sound_trace_child(const char *prefix){
 char path[1024];memset(&alpha_sound_fetch,0,sizeof(alpha_sound_fetch));alpha_sound_fetch.initialized=1;
 snprintf(path,sizeof(path),"%s.sound.trace",prefix);alpha_sound_fetch.out=fopen(path,"wb");
 alpha_sound_fetch.seen=calloc(1u<<18,sizeof(*alpha_sound_fetch.seen));
 if(!alpha_sound_fetch.out||!alpha_sound_fetch.seen)exit(98);setvbuf(alpha_sound_fetch.out,NULL,_IONBF,0);
}
static void alpha_sound_fetch_begin(m68k *m){
 if(!alpha_sound_fetch.initialized){
  alpha_sound_fetch.initialized=1;const char *path=getenv("ALPHA_SATURN_SOUND_FETCH_TRACE");
  if(path){alpha_sound_fetch.out=fopen(path,"wb");alpha_sound_fetch.seen=calloc(1u<<18,sizeof(*alpha_sound_fetch.seen));
   if(!alpha_sound_fetch.out||!alpha_sound_fetch.seen)exit(98);}
 }
 alpha_sound_fetch.active=alpha_sound_fetch.out && (m->pc&0x00ffffffu)<0x80000u;
 if(!alpha_sound_fetch.active)return;
 alpha_sound_fetch.pc=m->pc;alpha_sound_fetch.cycles=m->cycles;alpha_sound_fetch.length=0;
 memset(alpha_sound_fetch.bytes,0,10);
}
static void alpha_sound_fetch_word(m68k *m,uint32_t value,unsigned size){
 if(!alpha_sound_fetch.active)return;
 if(alpha_sound_fetch.length+size>10 || m->pc!=alpha_sound_fetch.pc+alpha_sound_fetch.length)exit(98);
 for(unsigned i=0;i<size;++i)alpha_sound_fetch.bytes[alpha_sound_fetch.length++]=value>>(8*(size-1-i));
}
static void alpha_sound_fetch_end(m68k *m){
 (void)m;if(!alpha_sound_fetch.active)return;alpha_sound_fetch.active=0;
 unsigned length=alpha_sound_fetch.length;uint32_t pc=alpha_sound_fetch.pc&0x00ffffffu,hash=2166136261u^pc;
 for(unsigned i=0;i<length;++i)hash=(hash^alpha_sound_fetch.bytes[i])*16777619u;
 unsigned slot=hash&((1u<<18)-1);
 while(alpha_sound_fetch.seen[slot].length){
  alpha_sound_fetch_seen *e=&alpha_sound_fetch.seen[slot];
  if(e->pc==pc && e->length==length && !memcmp(e->bytes,alpha_sound_fetch.bytes,length))return;
  slot=(slot+1)&((1u<<18)-1);
 }
 if(!length || ++alpha_sound_fetch.count>150000)exit(98);
 alpha_sound_fetch_seen *e=&alpha_sound_fetch.seen[slot];e->pc=pc;e->length=length;memcpy(e->bytes,alpha_sound_fetch.bytes,length);
 fprintf(alpha_sound_fetch.out,"%08x ",pc);
 for(unsigned i=0;i<length;++i)fprintf(alpha_sound_fetch.out,"%02x",e->bytes[i]);
 fprintf(alpha_sound_fetch.out," %llu\n",(unsigned long long)alpha_sound_fetch.cycles);
 if(!(alpha_sound_fetch.count&255))fflush(alpha_sound_fetch.out);
}
static void alpha_sound_observe(m68k *m){
 alpha_sound_fetch_begin(m);
 static int initialized;static FILE *out;static alpha_sound_seen *seen;static unsigned count;
 if(!initialized){
  initialized=1;const char *path=getenv("ALPHA_SATURN_SOUND_TRACE");
  if(path){out=fopen(path,"wb");seen=calloc(1u<<18,sizeof(*seen));if(!out||!seen)exit(94);}
 }
 if(!out)return;
 uint32_t pc=m->pc&0x00ffffffu;
 if(pc>=0x80000u)return;
 saturn *s=(saturn *)m->sys;uint8_t bytes[10];uint32_t hash=2166136261u^pc;
 for(unsigned i=0;i<10;++i){bytes[i]=s->sound_ram[(pc+i)&0x7ffffu];hash=(hash^bytes[i])*16777619u;}
 unsigned slot=hash&((1u<<18)-1);
 while(seen[slot].used){
  if(seen[slot].pc==pc && !memcmp(seen[slot].bytes,bytes,10))return;
  slot=(slot+1)&((1u<<18)-1);
 }
 if(count>=150000){fprintf(stderr,"Sound code observer capacity reached\n");exit(95);}
 seen[slot].used=1;seen[slot].pc=pc;memcpy(seen[slot].bytes,bytes,10);++count;
 fprintf(out,"%08x ",pc);for(unsigned i=0;i<10;++i)fprintf(out,"%02x",bytes[i]);
 fprintf(out," %llu\n",(unsigned long long)m->cycles);if(!(count&255))fflush(out);
}
static void alpha_sound_observe_reset(m68k *m){
 static unsigned resets;const char *prefix=getenv("ALPHA_SATURN_SOUND_IMAGES");
 if(!prefix)return;
 if(resets>=16){fprintf(stderr,"Sound reset observer capacity reached\n");exit(96);}
 char path[1024];snprintf(path,sizeof(path),"%s%02u.bin",prefix,resets++);
 FILE *out=fopen(path,"wb");saturn *s=(saturn *)m->sys;
 if(!out || fwrite(s->sound_ram,1,0x8000,out)!=0x8000 || fclose(out))exit(96);
 fprintf(stderr,"SOUND_RESET pc=%08x sp=%08x image=%s\n",m->pc,m->a[7],path);
}
