/* Host closes live guest carriers before destroying its window/audio/memory. */
#include "psprecomp/hle.h"
#include "psprecomp/dispatch.h"
#include "crypto/sha1.h"
#include <stdio.h>
#include <stdlib.h>

#define REQUIRE(c) do { if (!(c)) { fprintf(stderr,"shutdown line %d: %s\n",__LINE__,#c); exit(1); } } while (0)
static unsigned entered, resumed;
static uint32_t call(const char *name, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    psp_cpu.r[4]=a; psp_cpu.r[5]=b; psp_cpu.r[6]=c; psp_cpu.r[7]=d;
    psp_hle_call(psp_nid(name)); return psp_cpu.r[2];
}
static void worker(void) {
    REQUIRE(psp_threadman_shutdown()==-1); /* A guest cannot tear down its host. */
    ++entered;
    for (;;) {
        call("sceKernelSleepThread",0,0,0,0);
        ++resumed;
    }
}
int main(void) {
    REQUIRE(psp_mem_init()==0); psp_hle_init();
    psp_register(0x08801000,worker);
    uint32_t boot_stack=psp_sysmem_alloc(0x1000,1); REQUIRE(boot_stack!=0);
    psp_cpu.r[29]=boot_stack+0x1000-32;
    psp_write8(0x08808000,0);
    for (unsigned round=0;round<8;++round) {
        uint32_t free_before=psp_sysmem_free();
        uint32_t ids[8]; entered=resumed=0;
        for (unsigned i=0;i<8;++i) {
            psp_write32(psp_cpu.r[29]+16,0); psp_write32(psp_cpu.r[29]+20,0);
            ids[i]=call("sceKernelCreateThread",0x08808000,0x08801000,32,0x4000);
            REQUIRE((int32_t)ids[i]>0);
            REQUIRE(call("sceKernelStartThread",ids[i],0,0,0)==0);
        }
        if (round&1) {
            for(unsigned n=0;n<100&&entered!=8;++n)psp_threadman_yield();
            REQUIRE(entered==8);
        }
        psp_cpu.r[16]=0x12345678;
        REQUIRE(psp_threadman_shutdown()==0);
        REQUIRE(psp_cpu.r[16]==0x12345678);
        REQUIRE(entered==((round&1)?8u:0u)); REQUIRE(resumed==0);
        for(unsigned i=0;i<8;++i) {
            REQUIRE(call("sceKernelGetThreadExitStatus",ids[i],0,0,0)==SCE_KERNEL_ERROR_THREAD_TERMINATED);
        }
        REQUIRE(psp_sysmem_free()==free_before);
        REQUIRE(psp_threadman_shutdown()==0); /* Idempotent after a clean stop. */
        psp_threadman_reset(); /* Must not abort, reuse live records, or deadlock. */
    }
    REQUIRE(psp_mem_bad_access==0);psp_mem_free();
    puts("Host shutdown: 64 pending/sleeping carriers joined; registers and heap preserved; eight cold reboots passed");
    return 0;
}
