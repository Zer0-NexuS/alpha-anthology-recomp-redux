// The same wait/cancellation test builds for Windows and the private host.
// A host run is never a Windows timer-precision or FPS measurement.
#include "frame_deadline.h"
#include "../src/anthology_timing.h"
#include <cstdio>
#include <thread>
using namespace alpha::saturn;
int main(){try{
 unsigned checks=0;auto check=[&](bool ok){++checks;if(!ok)throw std::runtime_error("Frame deadline contract failed");};
 for(std::int64_t ns=1;ns<=1000000;++ns){const auto ticks=-FrameDeadline::relative100ns(ns);check(ticks*100>=ns&&ticks*100-ns<100);}
 check(FrameDeadline::relative100ns(0)==0);check(FrameDeadline::relative100ns(-1)==0);
 for(std::uint64_t f=0;f<100000;++f){auto dt=alpha::gameTimeNs(f+1)-alpha::gameTimeNs(f);check(dt==16767999||dt==16768000);}
 FrameDeadline timer;std::mutex mutex;std::condition_variable wake;bool stop=false,armed=false;
 auto deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(10);
 {std::unique_lock lock(mutex);timer.wait(lock,wake,deadline,[&]{return stop;});check(lock.owns_lock());}
 check(std::chrono::steady_clock::now()>=deadline);
 for(unsigned i=0;i<32;++i){
  stop=armed=false;bool completed=false;
  std::thread worker([&]{std::unique_lock lock(mutex);armed=true;wake.notify_all();timer.wait(lock,wake,std::chrono::steady_clock::now()+std::chrono::seconds(2),[&]{return stop;});completed=stop&&lock.owns_lock();});
  {std::unique_lock lock(mutex);wake.wait(lock,[&]{return armed;});stop=true;}
  timer.notify();wake.notify_all();worker.join();check(completed);
 }
 // A signal already represented by the predicate must not be cleared/lost.
 {std::unique_lock lock(mutex);stop=true;timer.notify();timer.wait(lock,wake,std::chrono::steady_clock::now()+std::chrono::seconds(2),[&]{return stop;});check(lock.owns_lock());}
 std::printf("{\"passed\":true,\"checks\":%u,\"stop_wake_races\":32,\"no_early_deadline\":true,\"fractional_game_clock_unchanged\":true,\"windows_timer_executed\":%s}\n",checks,
#ifdef _WIN32
 "true"
#else
 "false"
#endif
 );return 0;
}catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}}
