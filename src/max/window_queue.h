#pragma once
#include "draw_packet.h"
#include <condition_variable>
#include <deque>
#include <future>
#include <functional>
#include <mutex>
namespace alpha::max {
// Bounded FIFO: GPU packets and explicit CPU read barriers retain VM order.
// Only the window thread executes work. Shutdown keeps pumping until the VM
// has joined, so a full queue or a pending read cannot deadlock destruction.
class WindowQueue {
 struct Read {std::uint32_t target;std::promise<std::vector<std::uint32_t>> result;};
 struct Work {std::unique_ptr<DrawPacket> packet;std::shared_ptr<Read> read;};
 std::mutex mutex_;std::condition_variable space_;std::deque<Work> pending_;
 std::function<void()> wake_;
 void push(Work work){std::unique_lock lock(mutex_);space_.wait(lock,[&]{return pending_.size()<6;});pending_.push_back(std::move(work));lock.unlock();if(wake_)wake_();}
public:
 // Installed before the native worker starts; not mutated while it is live.
 void setWake(std::function<void()> wake){wake_=std::move(wake);}
 bool pending(){std::lock_guard lock(mutex_);return !pending_.empty();}
 void submit(DrawPacket&& packet){push({std::make_unique<DrawPacket>(std::move(packet)),{}});}
 std::vector<std::uint32_t> read(std::uint32_t target){auto request=std::make_shared<Read>();request->target=target;auto answer=request->result.get_future();push({{},request});return answer.get();}
 template<class Submit,class Readback> unsigned drain(Submit submit,Readback readback){
  unsigned count=0;
  for(;;){Work work;{std::lock_guard lock(mutex_);if(pending_.empty())break;work=std::move(pending_.front());pending_.pop_front();}space_.notify_all();
   if(work.packet)submit(*work.packet);
   else try{work.read->result.set_value(readback(work.read->target));}catch(...){work.read->result.set_exception(std::current_exception());throw;}
   ++count;
  }return count;
 }
};
}
