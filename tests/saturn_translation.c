/* Verify actual patched ISO reads and unchanged CD audio without a CPU/GPU. */
#include "translation.h"
#include <sodium.h>
#include <stdlib.h>
#include <string.h>
typedef struct {const char *path;size_t size;unsigned char sha[32];} expected_file;
#include "translation_expected.inc"
static unsigned progress_calls;
static void progress(void *unused,unsigned value,const char *label){(void)unused;(void)label;if(value>100)abort();++progress_calls;}
int main(int argc,char **argv){
 if(argc!=4||sodium_init()<0)return 2;disc original={0},patched={0};iso_fs files={0};char error[256];
 if(disc_open(&original,argv[1])||disc_open(&patched,argv[1]))return 3;
 remove(argv[3]);if(!alpha_saturn_translation_attach(&patched,argv[2],argv[3],progress,NULL,error,sizeof(error))){fprintf(stderr,"%s\n",error);return 4;}unsigned cold_progress=progress_calls;
 if(cold_progress<2||iso_read(&patched,&files))return 5;
 size_t total=0;unsigned checked=0;
 for(unsigned n=0;n<sizeof(expected)/sizeof(expected[0]);++n){const iso_entry *entry=NULL;for(int i=0;i<files.nentries;++i)if(!strcmp(files.entries[i].path,expected[n].path))entry=&files.entries[i];
  if(!entry||entry->size!=expected[n].size){fprintf(stderr,"PATCH_FILE extent %s\n",expected[n].path);return 6;}
  size_t size=0;void *data=iso_extract(&patched,entry,&size);unsigned char hash[32];if(!data||size!=entry->size)return 7;crypto_hash_sha256(hash,data,size);free(data);
  if(memcmp(hash,expected[n].sha,32)){fprintf(stderr,"PATCH_FILE bytes %s\n",expected[n].path);return 8;}total+=size;++checked;
 }
 iso_free(&files);unsigned audio=0;int64_t delta=(int64_t)patched.total_sectors-original.total_sectors;
 for(int i=1;i<original.ntracks;++i){if(original.tracks[i].mode!=TRACK_AUDIO)continue;uint32_t start=original.tracks[i].start_lba-original.tracks[i].pregap,end=i+1<original.ntracks?original.tracks[i+1].start_lba-original.tracks[i+1].pregap:original.total_sectors;
  for(uint32_t at=start;at<end;++at){unsigned char a[2352],b[2352];if(disc_read_raw(&original,at,a)||disc_read_raw(&patched,(uint32_t)((int64_t)at+delta),b)||memcmp(a,b,sizeof(a)))return 9;++audio;}
 }
 disc_close(&patched);if(alpha_saturn_translation_active(&patched))return 10;
 if(disc_open(&patched,argv[1]))return 11;progress_calls=0;
 if(!alpha_saturn_translation_attach(&patched,argv[2],argv[3],progress,NULL,error,sizeof(error))||progress_calls!=1)return 12;
 disc_close(&patched);if(iso_read(&original,&files))return 13;
 const iso_entry *program=NULL;for(int i=0;i<files.nentries;++i)if(!strcmp(files.entries[i].path,"/1STREAD.PRG"))program=&files.entries[i];size_t size=0;void *data=program?iso_extract(&original,program,&size):NULL;unsigned char hash[32];if(!data)return 14;crypto_hash_sha256(hash,data,size);free(data);if(memcmp(hash,original_program_sha256,32))return 15;
 iso_free(&files);disc_close(&original);
 printf("{\"passed\":true,\"translated_files_verified\":%u,\"translated_bytes_verified\":%zu,\"audio_frames_byte_identical\":%u,\"data_track_growth_sectors\":%lld,\"cold_validation_progress_callbacks\":%u,\"cached_progress_callbacks\":%u,\"japanese_program_unchanged\":true,\"runtime_patch_read_map\":true,\"gpu_execution_tested\":false}\n",checked,total,audio,(long long)delta,cold_progress,progress_calls);return 0;
}
