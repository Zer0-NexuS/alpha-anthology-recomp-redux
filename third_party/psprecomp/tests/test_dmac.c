/* DMA byte preservation and GPU ownership barriers, independent of game data. */
#include "psprecomp/hle.h"
#include "psprecomp/dispatch.h"
#include "crypto/sha1.h"
#include <stdio.h>
#include <stdlib.h>

static unsigned checks, events;
#define CHECK(x) do { ++checks; if (!(x)) { fprintf(stderr,"DMA failure line %d: %s\n",__LINE__,#x); exit(1); } } while(0)
static uint32_t seen_addr[4];
static int seen_write[4];
static void observer(uint32_t address, uint32_t bytes, int write, void *ctx) {
    (void)ctx;
    CHECK(events < 4);
    seen_addr[events] = address; seen_write[events++] = write;
    /* Simulate pending GPU output becoming CPU-visible at the read barrier. */
    if (!write) for (uint32_t i=0;i<bytes;++i) ((unsigned char *)psp_mem_ptr(address,bytes))[i]=(unsigned char)(i*73+11);
}
static uint32_t copy(uint32_t nid,uint32_t dst,uint32_t src,uint32_t bytes) {
    psp_cpu.r[PSP_REG_A0]=dst; psp_cpu.r[PSP_REG_A1]=src; psp_cpu.r[PSP_REG_A2]=bytes;
    psp_hle_call(nid); return psp_cpu.r[PSP_REG_V0];
}
#if PSPRECOMP_REAL_THREADS
static uint32_t busy_result;
static void competing_copy(void) {
    busy_result=copy(0xD97F94D8,PSP_RAM_BASE+0x8000,PSP_RAM_BASE+0x4000,32);
}
static void test_busy(void) {
    psp_register(0x08801000u,competing_copy);
    psp_cpu.r[PSP_REG_SP]=0x08810000u;
    psp_write32(psp_cpu.r[PSP_REG_SP]+16,0);psp_write32(psp_cpu.r[PSP_REG_SP]+20,0);
    psp_cpu.r[PSP_REG_A0]=0;psp_cpu.r[PSP_REG_A1]=0x08801000u;
    psp_cpu.r[PSP_REG_A2]=32;psp_cpu.r[PSP_REG_A3]=0x4000;
    psp_hle_call(psp_nid("sceKernelCreateThread"));
    uint32_t thread=psp_cpu.r[PSP_REG_V0];CHECK((int32_t)thread>0);
    psp_cpu.r[PSP_REG_A0]=thread;psp_cpu.r[PSP_REG_A1]=psp_cpu.r[PSP_REG_A2]=0;
    psp_hle_call(psp_nid("sceKernelStartThread"));CHECK(psp_cpu.r[PSP_REG_V0]==0);
    CHECK(copy(0x617F3FE6,PSP_RAM_BASE+0x800000,PSP_RAM_BASE+0x100000,0x800000)==0);
    CHECK(busy_result==0x80000021u);
    psp_cpu.r[PSP_REG_A0]=thread;psp_cpu.r[PSP_REG_A1]=psp_cpu.r[PSP_REG_A2]=0;
    psp_hle_call(psp_nid("sceKernelWaitThreadEnd"));CHECK(psp_cpu.r[PSP_REG_V0]==0);
    psp_hle_call(psp_nid("sceKernelDeleteThread"));CHECK(psp_cpu.r[PSP_REG_V0]==0);
}
#endif
int main(void) {
    CHECK(psp_mem_init()==0); psp_cpu_reset(); psp_hle_init();
    CHECK(psp_nid("sceDmacMemcpy")==0x617F3FE6u);
    CHECK(psp_nid("sceDmacTryMemcpy")==0xD97F94D8u);
    const uint32_t src=PSP_RAM_BASE+0x4000, dst=PSP_RAM_BASE+0x8000;
    unsigned char *s=psp_mem_ptr(src,4096),*d=psp_mem_ptr(dst,4096);
    for(unsigned n=1;n<=4096;n+=17) {
        for(unsigned i=0;i<4096;++i) {s[i]=(unsigned char)(i*31+n);d[i]=0x5a;}
        uint64_t before=psp_threadman_vtime_us();
        CHECK(copy(0x617F3FE6,dst|0x40000000u,src,n)==0);
        CHECK(psp_threadman_vtime_us()-before==(n>=272?n/236u:0));
        for(unsigned i=0;i<n;++i)CHECK(d[i]==s[i]);
        for(unsigned i=n;i<4096;++i)CHECK(d[i]==0x5a);
    }
    CHECK(copy(0xD97F94D8,dst,src,37)==0);
    for(unsigned i=0;i<256;++i)s[i]=(unsigned char)i;
    CHECK(copy(0x617F3FE6,src+3,src|0x40000000u,200)==0);
    for(unsigned i=0;i<200;++i)CHECK(s[i+3]==(unsigned char)i);
    psp_mem_set_vram_observer(observer,NULL);
    CHECK(copy(0x617F3FE6,PSP_VRAM_BASE+0x1000,PSP_VRAM_BASE|0x40000000u,1024)==0);
    CHECK(events==2 && seen_addr[0]==PSP_VRAM_BASE && seen_write[0]==0);
    CHECK(seen_addr[1]==PSP_VRAM_BASE+0x1000 && seen_write[1]==1);
    for(unsigned i=0;i<1024;++i)CHECK(psp_mem.vram[0x1000+i]==(unsigned char)(i*73+11));
    events=0;
    CHECK(copy(0x617F3FE6,dst,PSP_VRAM_BASE,1024)==0);
    CHECK(events==1 && !seen_write[0]);
    for(unsigned i=0;i<1024;++i)CHECK(d[i]==(unsigned char)(i*73+11));
    events=0;
    CHECK(psp_nid("sceKernelDcacheInvalidateRange")==0xBFA98062u);
    CHECK(copy(0xBFA98062,PSP_VRAM_BASE|0x40000000u,1024,0)==0);
    CHECK(events==1 && seen_addr[0]==PSP_VRAM_BASE && !seen_write[0]);
    events=0;
    CHECK(copy(0xBFA98062,PSP_VRAM_BASE+PSP_VRAM_SIZE-1,2,0)==SCE_KERNEL_ERROR_ILLEGAL_ADDR);
    CHECK(events==0);
    const uint32_t bad[][4]={
        {dst,src,0,0x80000104}, {0,src,1,0x80000103},
        {dst,0,1,0x80000103}, {dst,src,0xffffffff,0x80000023},
        {dst,src,0x80000000,0x80000023},
        {dst|0x80000000u,src,1,0x80000023},
        {PSP_VRAM_BASE+PSP_VRAM_SIZE-1,src,2,0x80000103},
        {dst,PSP_RAM_BASE+PSP_RAM_SIZE-1,2,0x80000103},
    };
    for(unsigned i=0;i<sizeof bad/sizeof *bad;++i) {
        uint64_t time=psp_threadman_vtime_us(); unsigned char saved=d[0];
        CHECK(copy(0x617F3FE6,bad[i][0],bad[i][1],bad[i][2])==bad[i][3]);
        CHECK(events==0 && d[0]==saved && time==psp_threadman_vtime_us());
    }
    CHECK(psp_mem_bad_access==0);
    psp_mem_set_vram_observer(NULL,NULL);
#if PSPRECOMP_REAL_THREADS
    test_busy();
#endif
    psp_threadman_reset(); psp_mem_free();
    printf("DMA: %u checks passed\n",checks);
    return 0;
}
