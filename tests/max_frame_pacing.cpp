// Discrete-event worker/window interaction. Rates below are a timing model,
// never measured Windows GPU/gameplay performance.
#include "../src/max/frame_pacing.h"
#include <algorithm>
#include <cstdio>
#include <stdexcept>
using ns=std::uint64_t;
static void need(bool ok,const char* error){if(!ok)throw std::runtime_error(error);}
struct Result{double hz;unsigned presents,idle,frames;};
static Result replay(bool legacy,unsigned hz,ns cpu,ns draw,bool sync){
 alpha::max::FramePacing pace;pace.reset(0);ns now=0,worker=cpu,first=0,last=0;unsigned frames=0,presents=0,idle=0;const ns refresh=1000000000ull/hz;
 while(frames<1200){
  const bool pending=now>=worker;
  const bool fresh=pending&&(legacy?now>=alpha::gameTimeNs(frames):pace.ready(now));
  if(fresh){++frames;if(!legacy)pace.released(now);}
  const bool present=legacy?(fresh||now>=ns(presents)*1000000000ull/60):pace.needsPresent(fresh,false,false,now);
  if(present){
   auto image=[&]{now+=draw;};auto release=[&]{worker=now+cpu;};auto scanout=[&]{++presents;if(!fresh)++idle;if(sync)now=(now/refresh+1)*refresh;};
   if(legacy){image();scanout();if(fresh)release();}
   else{alpha::max::presentCompletedFrame(fresh,image,release,scanout);pace.presented(now);}
  }
  if(fresh){if(frames==1)first=now;last=now;}
  if(legacy)now+=1000000;
  else if(now<worker)now=std::min(worker,now+1000000);
  else if(!pace.ready(now))now=pace.deadline();
  else ++now;
 }
 return {1199.0*1e9/double(last-first),presents,idle,frames};
}
int main()try{
 unsigned scenarios=0;double low=100,high=0;
 auto before=replay(true,60,2905000,233000,true);auto after=replay(false,60,2905000,233000,true);
 need(before.hz<31&&after.hz>59.4,"Owner-like workload must reproduce half refresh and recover in the model");
 for(unsigned hz:{60,120,144})for(ns cpu:{ns(2000000),ns(4000000),ns(8000000),ns(14000000)})for(bool sync:{false,true}){
  auto r=replay(false,hz,cpu,300000,sync);++scenarios;
  need(r.frames==1200&&r.idle<=1&&r.presents==r.frames+r.idle,"A game frame was dropped or idle VBlanks consumed");
  if(r.hz<59.4||r.hz>59.9){std::fprintf(stderr,"hz=%u cpu=%llu sync=%d result=%.6f\n",hz,(unsigned long long)cpu,int(sync),r.hz);throw std::runtime_error("Native rate changed with monitor refresh");}
  low=std::min(low,r.hz);high=std::max(high,r.hz);
 }
 alpha::max::FramePacing pace;constexpr ns origin=123456789;pace.reset(origin);
 for(unsigned n=0;n<36000;n++){auto due=origin+alpha::gameTimeNs(n);need(pace.deadline()==due&&pace.ready(due),"Rational deadline drift");if(n)need(!pace.ready(due-1),"Game released early");pace.released(due);}
 need(pace.missedSlots()==0,"Normal deadlines counted as missed");pace.reset(origin);pace.released(origin+75000000);need(!pace.ready(origin+75000000)&&pace.missedSlots()>0,"Stall produced catch-up burst");
 pace.reset(origin+99999999999ull);need(pace.ready(origin+99999999999ull)&&pace.missedSlots()==0,"Resume retained old debt");
 need(pace.needsPresent(false,false,false,0),"Initial window never drawn");pace.presented(0);need(!pace.needsPresent(false,false,false,1000000000),"Idle gameplay frame presented");need(pace.needsPresent(false,true,false,20000000)&&pace.needsPresent(false,false,true,1),"Paused UI or exposed window not drawn");
 bool released=false;alpha::max::presentCompletedFrame(false,[]{},[&]{released=true;},[]{});need(!released,"Terminal capture released the parked image");
 std::printf("{\"passed\":true,\"scenarios\":%u,\"original_timing_model_hz\":%.6f,\"corrected_owner_workload_model_hz\":%.6f,\"model_hz_min\":%.6f,\"model_hz_max\":%.6f,\"monitor_rates\":[60,120,144],\"target_hz\":59.637405,\"rational_deadlines_checked\":36000,\"windows_runtime_performance_measured\":false}\n",scenarios,before.hz,after.hz,low,high);
}catch(const std::exception&e){std::fprintf(stderr,"%s\n",e.what());return 1;}
