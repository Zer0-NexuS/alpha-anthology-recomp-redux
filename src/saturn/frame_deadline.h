#pragma once
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
namespace alpha::saturn {
// Windows condition-variable timeouts take whole milliseconds. Keep the
// fractional game deadline on a per-worker high-resolution timer instead.
// The event is reset only with the caller's state mutex held, so stop, pause
// and aspect changes cannot be lost between the predicate and kernel wait.
class FrameDeadline {
#ifdef _WIN32
 HANDLE timer_=nullptr,changed_=nullptr;
#endif
public:
 static constexpr std::int64_t relative100ns(std::int64_t remainingNs){
  return remainingNs>0?-(1+(remainingNs-1)/100):0;
 }
 FrameDeadline(){
#ifdef _WIN32
  timer_=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,TIMER_MODIFY_STATE|SYNCHRONIZE);
  if(!timer_)throw std::runtime_error("Cannot create high-resolution game timer");
  changed_=CreateEventW(nullptr,TRUE,FALSE,nullptr);
  if(!changed_){CloseHandle(timer_);timer_=nullptr;throw std::runtime_error("Cannot create game timer wake event");}
#endif
 }
 ~FrameDeadline(){
#ifdef _WIN32
  if(timer_){CancelWaitableTimer(timer_);CloseHandle(timer_);}if(changed_)CloseHandle(changed_);
#endif
 }
 FrameDeadline(const FrameDeadline&)=delete;
 FrameDeadline& operator=(const FrameDeadline&)=delete;
 void notify()noexcept{
#ifdef _WIN32
  SetEvent(changed_);
#endif
 }
 template<class Predicate> void wait(std::unique_lock<std::mutex>& lock,
   std::condition_variable& wake,std::chrono::steady_clock::time_point deadline,Predicate interrupted){
#ifdef _WIN32
  (void)wake;
  while(!interrupted()){
   auto remaining=std::chrono::duration_cast<std::chrono::nanoseconds>(deadline-std::chrono::steady_clock::now()).count();
   if(remaining<=0)return;
   if(!ResetEvent(changed_))throw std::runtime_error("Cannot reset game timer wake event");
   LARGE_INTEGER due{};due.QuadPart=relative100ns(remaining);
   if(!SetWaitableTimerEx(timer_,&due,0,nullptr,nullptr,nullptr,0))throw std::runtime_error("Cannot arm high-resolution game timer");
   HANDLE handles[]{changed_,timer_};lock.unlock();DWORD result=WaitForMultipleObjects(2,handles,FALSE,INFINITE);lock.lock();
   if(result!=WAIT_OBJECT_0&&result!=WAIT_OBJECT_0+1)throw std::runtime_error("High-resolution game timer wait failed");
   if(result==WAIT_OBJECT_0)CancelWaitableTimer(timer_);
  }
#else
  wake.wait_until(lock,deadline,interrupted);
#endif
 }
};
}
