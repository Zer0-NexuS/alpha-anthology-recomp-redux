#include "../src/max/host_shutdown.h"
extern "C" {
#include <psprecomp/hle.h>
#include <psprecomp/dispatch.h>
}
#include <iostream>
#include <thread>
static unsigned entered,resumed;
static void need(bool v,const char*s){if(!v)throw std::runtime_error(s);}
static uint32_t call(uint32_t nid,uint32_t a=0,uint32_t b=0,uint32_t c=0,uint32_t d=0){psp_cpu.r[4]=a;psp_cpu.r[5]=b;psp_cpu.r[6]=c;psp_cpu.r[7]=d;psp_hle_call(nid);return psp_cpu.r[2];}
static void worker(){++entered;for(;;){call(0x9ACE131Eu);++resumed;}}
int main()try{
 need(psp_mem_init()==0,"Memory init");psp_hle_init();psp_register(0x08801000,worker);auto stack=psp_sysmem_alloc(0x1000,1);need(stack,"Host stack");psp_cpu.r[29]=stack+0x1000-32;psp_write8(0x08808000,0);
 for(unsigned round=0;round<8;++round){
  alpha::MaxClock clock;psp_threadman_set_clock([](void*p){return static_cast<alpha::MaxClock*>(p)->microseconds();},&clock);auto free=psp_sysmem_free();entered=resumed=0;
  for(unsigned i=0;i<8;++i){psp_write32(psp_cpu.r[29]+16,0);psp_write32(psp_cpu.r[29]+20,0);auto id=call(0x446D8DE6u,0x08808000,0x08801000,32,0x4000);need(int32_t(id)>0,"Create native carrier");need(call(0xF475845Du,id)==0,"Start native carrier");}
  for(unsigned n=0;n<100&&entered!=8;++n)psp_threadman_yield();need(entered==8,"Sleeping native carriers");
  clock.pause(true);auto frozen=clock.microseconds();std::this_thread::sleep_for(std::chrono::microseconds(100));need(clock.microseconds()==frozen,"Pause clock");
  std::atomic<bool> stop=false;std::condition_variable wake;alpha::max::requestHostShutdown(clock,stop,wake);need(stop,"Host stop requested");std::this_thread::sleep_for(std::chrono::microseconds(100));need(clock.microseconds()>frozen,"Shutdown releases paused scheduler clock");
  need(psp_threadman_shutdown()==0,"Native shutdown");need(resumed==0,"No guest continuation after termination");need(psp_sysmem_free()==free,"Guest stacks returned");psp_threadman_set_clock(nullptr,nullptr);psp_threadman_reset();
 }psp_mem_free();std::cout<<"{\"passed\":true,\"paused_shutdown_rounds\":8,\"native_carriers_joined\":64,\"heap_restored\":true,\"production_shutdown_policy\":true}\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 2;}
