/* One-pass, read-only original/literal/fill map for the verified supplied
 * English patch. Guest code and assets come from the complete patched disc
 * view; Japanese bypasses this adapter. No persistent game image is written. */
#include "translation.h"
#include "translation_identity.h"
#include "chd_disc.h"
#include <sodium.h>
#define MINIZ_NO_ZLIB_COMPATIBLE_NAMES
#include "../../third_party/libchdr/deps/miniz-3.1.1/miniz.h"
#include <stdlib.h>
#include <string.h>
#include <limits.h>
typedef struct {uint64_t at,ref;uint32_t size,kind;} span;
typedef struct translation {
 disc *owner,original;span *spans;unsigned count;uint8_t *literals;
 uint64_t source_bytes,target_bytes;int64_t delta;
 uint32_t last_sector;uint8_t sector[2352];struct translation *next;
} translation;
static translation *contexts;
static translation *find(const disc *d){for(translation *c=contexts;c;c=c->next)if(c->owner==d)return c;return NULL;}
static uint32_t le32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint64_t le64(const uint8_t *p){return le32(p)|(uint64_t)le32(p+4)<<32;}
static int error(char *out,size_t size,const char *text){if(out&&size)snprintf(out,size,"%s",text);return 0;}
int alpha_saturn_translation_active(const disc *d){return find(d)!=NULL;}
void alpha_saturn_translation_detach(disc *d){translation **p=&contexts;while(*p){translation *c=*p;if(c->owner==d){*p=c->next;free(c->spans);free(c->literals);free(c);return;}p=&c->next;}}
const disc_track *alpha_saturn_translation_track(const disc *d,uint32_t lba){
 const translation *c=find(d);if(!c)return NULL;
 for(int i=0;i<d->ntracks;++i){uint32_t start=d->tracks[i].start_lba-d->tracks[i].pregap,end=i+1<d->ntracks?d->tracks[i+1].start_lba-d->tracks[i+1].pregap:d->total_sectors;if(lba>=start&&lba<end)return &d->tracks[i];}
 return NULL;
}
static int original_bytes(translation *c,uint64_t offset,uint8_t *out,size_t size){
 if(offset>c->source_bytes||size>c->source_bytes-offset)return -1;
 while(size){uint32_t sector=(uint32_t)(offset/2352u);unsigned local=(unsigned)(offset%2352u),n=2352-local;if(n>size)n=(unsigned)size;
  if(sector!=c->last_sector){if(alpha_saturn_disc_read_raw_original(&c->original,sector,c->sector))return -1;c->last_sector=sector;}
  memcpy(out,c->sector+local,n);out+=n;offset+=n;size-=n;
 }return 0;
}
static int mapped_bytes(translation *c,uint64_t offset,uint8_t *out,size_t size){
 if(offset>c->target_bytes||size>c->target_bytes-offset)return -1;
 unsigned lo=0,hi=c->count;while(lo<hi){unsigned mid=lo+(hi-lo)/2;if(c->spans[mid].at<=offset)lo=mid+1;else hi=mid;}if(!lo)return -1;unsigned index=lo-1;
 while(size){const span *p=&c->spans[index++];uint64_t local=offset-p->at;size_t n=p->size-(size_t)local;if(n>size)n=size;
  if(p->kind==0){if(original_bytes(c,p->ref+local,out,n))return -1;}
  else if(p->kind==1)memcpy(out,c->literals+p->ref+local,n);
  else memset(out,(unsigned char)p->ref,n);
  size-=n;out+=n;offset+=n;
 }return 0;
}
int alpha_saturn_translation_read_raw(disc *d,uint32_t lba,void *out){
 translation *c=find(d);if(!c)return -1;
 if((uint64_t)lba*2352u<c->target_bytes)return mapped_bytes(c,(uint64_t)lba*2352u,out,2352);
 int64_t original=(int64_t)lba-c->delta;if(original<0||original>UINT32_MAX)return -1;
 return alpha_saturn_disc_read_raw_original(&c->original,(uint32_t)original,out);
}
int alpha_saturn_translation_read_sector(disc *d,uint32_t lba,void *out,track_mode *mode){
 const disc_track *track=alpha_saturn_translation_track(d,lba);if(!track)return -1;if(mode)*mode=track->mode;if(track->mode==TRACK_AUDIO)return -2;
 uint8_t raw[2352];static const uint8_t sync[12]={0,255,255,255,255,255,255,255,255,255,255,0};
 if(alpha_saturn_translation_read_raw(d,lba,raw)||memcmp(raw,sync,12)||raw[15]!=1)return -1;memcpy(out,raw+16,2048);return 0;
}
/* Public original ABI: a single dispatch, with no target-copy chains. */
int disc_read_raw(disc *d,uint32_t lba,void *out){return alpha_saturn_translation_active(d)?alpha_saturn_translation_read_raw(d,lba,out):alpha_saturn_disc_read_raw_original(d,lba,out);}
int alpha_saturn_translation_attach(disc *d,const char *path,const char *cache,alpha_translation_progress progress,void *user,char *message,size_t capacity){
 if(!d||find(d)||!path||!*path)return error(message,capacity,"Invalid English translation configuration");
 FILE *file=fopen(path,"rb");if(!file)return error(message,capacity,"English translation data is missing. Re-extract the current update.");
 if(fseek(file,0,SEEK_END)||ftell(file)<136||ftell(file)>64*1024*1024){fclose(file);return error(message,capacity,"Invalid English translation data size");}
 size_t bytes=(size_t)ftell(file);rewind(file);uint8_t *data=malloc(bytes);if(!data){fclose(file);return error(message,capacity,"Cannot allocate translation data");}
 int read_ok=fread(data,1,bytes,file)==bytes;fclose(file);uint8_t digest[32];crypto_hash_sha256(digest,data,bytes);
 if(!read_ok||memcmp(digest,alpha_translation_pack_sha256,32)||memcmp(data,"ASPATCH2",8)){free(data);return error(message,capacity,"English translation data failed its integrity check");}
 uint64_t source=le64(data+8),target=le64(data+16);uint32_t count=le32(data+24),literal=le32(data+28),compressed=le32(data+32);
 if(!source||source%2352||!target||target%2352||!count||count>500000||literal>64*1024*1024||136ull+(uint64_t)count*16+compressed!=bytes||le32(data+36)||d->ntracks<1||d->tracks[0].mode!=TRACK_MODE1||d->tracks[0].start_lba){free(data);return error(message,capacity,"Unsupported English translation disc mapping");}
 translation *c=calloc(1,sizeof(*c));if(!c){free(data);return error(message,capacity,"Cannot allocate translation mapping");}
 c->owner=d;c->original=*d;c->source_bytes=source;c->target_bytes=target;c->count=count;c->last_sector=UINT32_MAX;c->delta=(int64_t)(target/2352)-(int64_t)(source/2352);
 c->spans=calloc(count,sizeof(*c->spans));c->literals=malloc(literal?literal:1);int valid=c->spans&&c->literals;uint64_t at=0;
 for(unsigned i=0;valid&&i<count;++i){const uint8_t *p=data+136+i*16;span *s=&c->spans[i];s->at=at;s->ref=le64(p);s->size=le32(p+8);s->kind=le32(p+12);
  valid=s->size&&s->size<=target-at&&s->kind<=2;
  if(s->kind<2){uint64_t limit=s->kind?literal:source;valid=valid&&s->ref<=limit&&s->size<=limit-s->ref;}else valid=valid&&s->ref<=255;at+=s->size;
 }
 mz_ulong unpacked=literal;if(!valid||at!=target||mz_uncompress(c->literals,&unpacked,data+136+(size_t)count*16,compressed)!=MZ_OK||unpacked!=literal){free(c->spans);free(c->literals);free(c);free(data);return error(message,capacity,"English translation mapping or compressed data is invalid");}
 uint8_t key[92]={0};memcpy(key,"ASVERI01",8);int has_identity=alpha_saturn_chd_identity(d,key+8);memcpy(key+28,alpha_translation_pack_sha256,32);memcpy(key+60,data+104,32);int cached=0;
 if(has_identity&&cache&&*cache){FILE *proof=fopen(cache,"rb");if(proof){uint8_t previous[92];cached=fread(previous,1,92,proof)==92&&fgetc(proof)==EOF&&!memcmp(previous,key,92);fclose(proof);}}
 if(!cached){
  if(progress)progress(user,0,"Checking original game for English translation");
  crypto_hash_sha256_state hash;crypto_hash_sha256_init(&hash);uint8_t *block=malloc(1024*1024);valid=block!=NULL;
  for(uint64_t offset=0;valid&&offset<source;){size_t n=(size_t)(source-offset);if(n>1024*1024)n=1024*1024;if(original_bytes(c,offset,block,n)){valid=0;break;}crypto_hash_sha256_update(&hash,block,n);offset+=n;if(progress)progress(user,(unsigned)(offset*100/source),"Checking original game for English translation");}
  free(block);crypto_hash_sha256_final(&hash,digest);valid=valid&&!memcmp(digest,data+104,32);
  if(!valid){free(c->spans);free(c->literals);free(c);free(data);return error(message,capacity,"English translation requires the original Japanese game data; its checksum did not match");}
  if(has_identity&&cache&&*cache){FILE *proof=fopen(cache,"wb");if(proof){fwrite(key,1,92,proof);fclose(proof);}}
 }
 free(data);int64_t total=(int64_t)d->total_sectors+c->delta;if(total<0||total>UINT32_MAX){free(c->spans);free(c->literals);free(c);return error(message,capacity,"English disc extent is outside supported bounds");}
 for(int i=1;i<d->ntracks;++i)d->tracks[i].start_lba=(uint32_t)((int64_t)d->tracks[i].start_lba+c->delta);d->total_sectors=(uint32_t)total;c->next=contexts;contexts=c;
 fprintf(stderr,"SATURN_TRANSLATION language=English version=3.0b standard=true spans=%u data_track_frames=%llu original_track_frames=%llu source_verification_cached=%d single_pass=true\n",count,(unsigned long long)(target/2352),(unsigned long long)(source/2352),cached);
 if(progress)progress(user,100,"English translation ready");return 1;
}

#ifdef ALPHA_SATURN_DIAGNOSTICS
int alpha_saturn_translation_diagnostic_rebind(disc *owner,const disc *fresh){
 translation *c=find(owner);unsigned char before[20],after[20];
 if(!c||!fresh||fresh->nfiles||!alpha_saturn_chd_identity(&c->original,before)||!alpha_saturn_chd_identity(fresh,after)||memcmp(before,after,20)||
    fresh->ntracks!=c->original.ntracks||fresh->total_sectors!=c->original.total_sectors||fresh->pregap_in_file!=c->original.pregap_in_file||memcmp(fresh->tracks,c->original.tracks,sizeof(fresh->tracks)))return 0;
 /* Do not close the inherited description: the parent still owns its offset.
  * The owner keeps its translated TOC, and both raw paths use the fresh handle. */
 c->original=*fresh;c->last_sector=UINT32_MAX;owner->chd_context=fresh->chd_context;return 1;
}
#endif
