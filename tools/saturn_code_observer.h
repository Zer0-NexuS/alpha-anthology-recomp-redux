/* Read-only development observer. Called after the actual instruction fetch.
 * Distinct PC/opcode versions are retained; no guest memory or clocks change.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "saturn.h"
static void alpha_write32(FILE *f,uint32_t n){
    unsigned char b[4]={n,n>>8,n>>16,n>>24};
    if(fwrite(b,1,4,f)!=4){fprintf(stderr,"Saturn trace write failed\n");exit(92);}
}
static int initialized;
static FILE *file,*windows;
static uint64_t *seen;
static unsigned count;
/* Only disposable forked oracle children call this. Inherited streams remain
 * untouched; each child records actual fetches to independent new files. */
void alpha_saturn_code_trace_child(const char *prefix){
    char path[1024];initialized=1;count=0;seen=calloc(1u<<20,sizeof(*seen));
    snprintf(path,sizeof(path),"%s.code.trace",prefix);file=fopen(path,"wb");
    snprintf(path,sizeof(path),"%s.windows.bin",prefix);windows=fopen(path,"wb");
    if(!seen||!file||!windows)exit(90);
    setvbuf(file,NULL,_IONBF,0);setvbuf(windows,NULL,_IONBF,0);fwrite("SWIN0001",1,8,windows);
}
static void alpha_saturn_observe(sh2 *cpu,uint32_t pc,uint16_t op,uint64_t cycle) {
    unsigned core=cpu->is_slave;
    if(!initialized){
        const char *path=getenv("ALPHA_SATURN_CODE_TRACE");
        initialized=1;
        if(path){
            file=fopen(path,"wb");
            seen=calloc(1u<<20,sizeof(*seen));
            if(!file || !seen){fprintf(stderr,"Cannot initialize Saturn code observer\n");exit(90);}
            const char *wp=getenv("ALPHA_SATURN_CODE_WINDOWS");
            if(wp){windows=fopen(wp,"wb");if(!windows)exit(90);fwrite("SWIN0001",1,8,windows);}
        }
    }
    if(!file)return;
    uint64_t key=((uint64_t)(pc&0x07ffffffu)<<18)|((uint64_t)op<<2)|(core+1u);
    unsigned i=(unsigned)((key*11400714819323198485ull)>>44);
    while(seen[i] && seen[i]!=key)i=(i+1)&((1u<<20)-1);
    if(seen[i])return;
    if(count>=700000){fprintf(stderr,"Saturn observer table capacity reached\n");exit(91);}
    seen[i]=key;++count;
    fprintf(file,"%u %08x %04x %llu\n",core,pc,op,(unsigned long long)cycle);
    if(windows){
        uint32_t physical=pc&0x07ffffffu,base=physical&~63u;
        const uint8_t *p=NULL;
        saturn *s=cpu->sys;
        if(base<0x00100000u)p=s->bios+(base&0x7ffffu);
        else if(base>=0x06000000u)p=s->wram_h+(base&0xfffffu);
        else if(base>=0x00200000u && base<0x00300000u)p=s->wram_l+(base&0xfffffu);
        else if(base>=0x02400000u && base<0x02800000u)p=s->alpha_dram4+(base-0x02400000u);
        if(p){
            unsigned at=physical-base;
            unsigned memory_word=(unsigned)p[at]<<8|p[at+1];
            alpha_write32(windows,core);alpha_write32(windows,pc);alpha_write32(windows,op);
            alpha_write32(windows,base);alpha_write32(windows,memory_word!=op);
            if(fwrite(p,1,64,windows)!=64)exit(92);
        }
    }
    if(!(count&255))fflush(file);
}
