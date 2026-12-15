#pragma once
#include <chrono>
#include <cstdint>
#include <mutex>
namespace alpha {
/* One paused-aware monotonic timeline shared by every game/audio thread. */
class MaxClock {
    using Source=std::uint64_t(*)(void*);
    static std::uint64_t steady(void*) {return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();}
    Source source_;void *context_;std::uint64_t anchor_,elapsed_=0;bool paused_=false;
    std::mutex mutex_;
public:
    explicit MaxClock(Source source=steady,void *context=nullptr):source_(source),context_(context),anchor_(source(context)){}
    std::uint64_t microseconds() {std::lock_guard lock(mutex_);return elapsed_+(paused_?0:source_(context_)-anchor_);}
    void pause(bool value) {std::lock_guard lock(mutex_);if(value==paused_)return;
        auto now=source_(context_);if(value)elapsed_+=now-anchor_;else anchor_=now;paused_=value;}
};
}
