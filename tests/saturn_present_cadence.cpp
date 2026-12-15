// Discrete-event worker/display test. It exercises pacing interactions rather
// than asserting a copy of PresentGate's implementation.
#include "present_gate.h"
#include "../src/anthology_timing.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
using ns=std::uint64_t;
struct Result{double rate;unsigned presents,stale;};
static Result replay(bool old,ns cpu,ns enqueue,ns refresh){
 alpha::saturn::PresentGate gate;ns now=0,worker=cpu;unsigned frames=0,presents=0,stale=0;ns first=0,last=0;
 while(frames<1200){
  bool fresh=now>=worker;
  if(fresh){now+=enqueue;if(!frames)first=now;last=now;++frames;worker=std::max(now,alpha::gameTimeNs(frames))+cpu;}
  if(old||gate.needed(fresh,false,false)){
   ++presents;if(!fresh)++stale;now=(now/refresh+1)*refresh;
  }else now=std::min(worker,now+1000000u);
 }
 return {1199.0*1e9/double(last-first),presents,stale};
}
int main(){
 unsigned cases=0;double worst=1000,bestGain=0;
 for(ns hz:{ns(60),ns(120),ns(144)})for(ns cpu:{ns(2000000),ns(6000000),ns(10000000),ns(14000000)})for(ns submit:{ns(0),ns(500000)}){
  auto before=replay(true,cpu,submit,1000000000u/hz),after=replay(false,cpu,submit,1000000000u/hz);++cases;
  if(after.stale>1||after.presents!=1201||after.rate<59.4||after.rate>59.9){std::fprintf(stderr,"Cadence failure monitor=%llu cpu_ns=%llu submit_ns=%llu after=%.6f stale=%u presents=%u\n",(unsigned long long)hz,(unsigned long long)cpu,(unsigned long long)submit,after.rate,after.stale,after.presents);return 1;}
  worst=std::min(worst,after.rate);bestGain=std::max(bestGain,after.rate-before.rate);
 }
 alpha::saturn::PresentGate ui;ui.needed(false,false,false);
 for(unsigned i=0;i<20;++i)if(!ui.needed(false,true,false))return 2;
 if(!ui.needed(false,false,true))return 3;
 std::printf("{\"passed\":true,\"worker_display_scenarios\":%u,\"lowest_simulated_game_hz\":%.6f,\"largest_simulated_hz_gain\":%.6f,\"windows_gpu_execution\":false,\"scope\":\"Deterministic pacing model, not measured Windows FPS\"}\n",cases,worst,bestGain);
}
