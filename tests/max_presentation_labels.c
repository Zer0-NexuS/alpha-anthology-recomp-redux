#include "../src/max_video_output.h"
#include <psprecomp/mem.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(v) do{if(!(v)){fprintf(stderr,"Presentation text check failed at %d\n",__LINE__);return 1;}}while(0)
int main(int argc,char** argv){
 CHECK(argc==2&&psp_mem_init()==0);
 FILE* f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);long length=ftell(f);rewind(f);CHECK(length==2969492);
 unsigned char* original=malloc(length),*after=malloc(length);CHECK(original&&after);
 CHECK(fread(original,1,length,f)==(size_t)length&&fclose(f)==0);
 CHECK(psp_mem_write_block(0x08804000,original,length)==0);
 CHECK(alpha_max_video_patch_labels()==0&&alpha_max_video_patch_labels()==0);
 CHECK(psp_mem_read_block(after,0x08804000,length)==0);
 memcpy(original+0x089FF8B4-0x08804000,"16:9 ",5);
 original[0x089FD0F0-0x08804000]=0;
 CHECK(!memcmp(original,after,length));
 CHECK(psp_read8(0x089FD0F0)==0&&psp_read8(0x089FD0F1)=='O');
 psp_write8(0x089FD0F1,'?');CHECK(alpha_max_video_patch_labels()==-1);
 free(original);free(after);psp_mem_free();
 puts("{\"passed\":true,\"original_image_bytes_checked\":2969492,\"only_requested_text_bytes_changed\":true,\"idempotent\":true,\"unexpected_image_rejected\":true,\"boot_tasks_and_save_messages_unchanged\":true}");return 0;
}
