#pragma once
#include "core_budget.h"
#include <condition_variable>
#include <future>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <thread>
namespace alpha::gpu {
// One running task and one bounded pending task. Inputs must remain immutable
// until the future completes; preparation never owns execution or GPU calls.
template<class Result> class PreparationLane {
 std::mutex mutex_;std::condition_variable wake_;bool stopping_=false;
 std::optional<std::packaged_task<Result()>> pending_;std::thread thread_;
public:
 PreparationLane(unsigned role,const char *name):thread_([this,role,name]{coreRole(role,name);for(;;){std::packaged_task<Result()> task;{std::unique_lock lock(mutex_);wake_.wait(lock,[&]{return stopping_||pending_.has_value();});if(!pending_)return;task=std::move(*pending_);pending_.reset();}wake_.notify_all();task();}}){}
 ~PreparationLane(){{std::lock_guard lock(mutex_);stopping_=true;}wake_.notify_all();if(thread_.joinable())thread_.join();}
 template<class Function> std::future<Result> start(Function function){
  std::packaged_task<Result()> task(std::move(function));auto future=task.get_future();
  {std::unique_lock lock(mutex_);wake_.wait(lock,[&]{return stopping_||!pending_;});if(stopping_)throw std::runtime_error("GPU preparation has stopped");pending_.emplace(std::move(task));}wake_.notify_all();return future;
 }
};
}
