/* Shared task-slot ownership requires an actual wakeup; no game data. */
#include "psprecomp/hle.h"
#include "psprecomp/dispatch.h"
#include "crypto/sha1.h"
#include <stdio.h>
#include <stdlib.h>

#define REQUIRE(c) do { if (!(c)) { fprintf(stderr,"sleep handoff: line %d: %s\n",__LINE__,#c); exit(1); } } while (0)
static uint32_t boot, slot = 0xFFFFFFFFu, arrived, visits[2];
static uint32_t call(const char *name, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    psp_cpu.r[4]=a; psp_cpu.r[5]=b; psp_cpu.r[6]=c; psp_cpu.r[7]=d;
    psp_hle_call(psp_nid(name)); return psp_cpu.r[2];
}
static void worker(void) {
    uint32_t index=psp_read32(psp_cpu.r[5]);
    REQUIRE(index<2);
    arrived|=1u<<index;
    for (unsigned round=0;round<3;round++) {
        REQUIRE(call("sceKernelSleepThread",0,0,0,0)==0);
        REQUIRE(slot==index);
        visits[index]++;
        REQUIRE(call("sceKernelWakeupThread",boot,0,0,0)==0);
    }
    psp_cpu.r[2]=index+1;
}
int main(void) {
    REQUIRE(psp_mem_init()==0); psp_cpu_reset(); psp_cpu.r[29]=0x08810000u; psp_hle_init();
    boot=call("sceKernelGetThreadId",0,0,0,0); REQUIRE(boot!=0);
    psp_register(0x08801000u,worker);
    uint32_t ids[2];
    for (unsigned i=0;i<2;i++) {
        psp_cpu.r[8]=0;
        ids[i]=call("sceKernelCreateThread",0,0x08801000u,32,0x4000);
        REQUIRE((int32_t)ids[i]>0); psp_write32(0x08809000u+i*4,i);
        REQUIRE(call("sceKernelStartThread",ids[i],4,0x08809000u+i*4,0)==0);
    }
    for (unsigned i=0;i<8;i++) psp_threadman_frame_wait();
    REQUIRE(arrived==3 && visits[0]==0 && visits[1]==0);
    for (unsigned round=0;round<3;round++) for (unsigned i=0;i<2;i++) {
        slot=i;
        REQUIRE(call("sceKernelWakeupThread",ids[i],0,0,0)==0);
        REQUIRE(call("sceKernelSleepThread",0,0,0,0)==0);
        REQUIRE(visits[i]==round+1);
    }
    for (unsigned i=0;i<2;i++) {
        REQUIRE(call("sceKernelWaitThreadEnd",ids[i],0,0,0)==i+1);
        REQUIRE(call("sceKernelDeleteThread",ids[i],0,0,0)==0);
    }
    REQUIRE(call("sceKernelWakeupThread",boot,0,0,0)==0);
    REQUIRE(call("sceKernelWakeupThread",boot,0,0,0)==0);
    REQUIRE(call("sceKernelSleepThread",0,0,0,0)==0);
    REQUIRE(call("sceKernelCancelWakeupThread",boot,0,0,0)==1);
    psp_threadman_reset(); psp_mem_free();
    puts("sleep handoff: no spontaneous resumes, six owned tasks, queued wakeups passed");
    return 0;
}
