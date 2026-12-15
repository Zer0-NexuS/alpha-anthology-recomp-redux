#pragma once
#include "draw_packet.h"
#include <condition_variable>
#include <future>
#include <functional>
#include <mutex>
#include <optional>
#include <stdexcept>
namespace alpha::naomi {
class WindowQueue {
public:
    std::function<void()> on_ready;
    struct Request {DrawPacket packet;std::promise<std::vector<std::uint32_t>> result;};
private:
    std::mutex mutex_;std::condition_variable ready_;std::optional<Request> request_;bool stopped_=false;
public:
    std::vector<std::uint32_t> submit(DrawPacket packet){
        Request request{std::move(packet),{}};auto future=request.result.get_future();
        {std::unique_lock lock(mutex_);ready_.wait(lock,[&]{return stopped_||!request_;});if(stopped_)throw std::runtime_error("NAOMI graphics stopped");request_.emplace(std::move(request));}
        ready_.notify_all();if(on_ready)on_ready();return future.get();
    }
    std::optional<Request> take(){std::lock_guard lock(mutex_);if(!request_)return{};auto out=std::move(request_);request_.reset();ready_.notify_all();return out;}
    bool pending(){std::lock_guard lock(mutex_);return bool(request_);}
    void stop(){std::lock_guard lock(mutex_);stopped_=true;if(request_){request_->result.set_exception(std::make_exception_ptr(std::runtime_error("NAOMI graphics stopped")));request_.reset();}ready_.notify_all();}
};
}
