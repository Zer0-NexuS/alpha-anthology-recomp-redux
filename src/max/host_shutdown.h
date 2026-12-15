#pragma once
#include "../max_clock.h"
#include <atomic>
#include <condition_variable>
namespace alpha::max {
inline void requestHostShutdown(MaxClock& clock,std::atomic<bool>& stop,std::condition_variable& wake){
    // A pause-menu exit must release scheduler deadlines while guest carriers
    // join. Leave the window/GPU and audio objects alive until the join finishes.
    clock.pause(false);stop.store(true);wake.notify_all();
}
}
