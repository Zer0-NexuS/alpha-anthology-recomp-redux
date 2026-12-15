#pragma once
#include "timing.h"
#include <cmath>
#include <cstdint>
namespace alpha::naomi {
// Use the display as the sole pacing clock only when its supported VSync
// interval produces 60 Hz. Other displays and VSync OFF use the rational clock.
inline unsigned sixtyHzVsyncInterval(double refresh){
    if(!std::isfinite(refresh)||refresh<=0)return 0;
    const auto interval=std::lround(refresh/60.0);
    return interval>=1&&interval<=4&&std::abs(refresh/double(interval)-60.0)<=0.01?unsigned(interval):0;
}
// On a non-matching refresh (e.g.144Hz), the software clock owns the60Hz
// field rate. A second queue slot lets offscreen feedback work overlap the
// previous scan-out rather than waiting behind its unrelated display tick.
inline unsigned presentationQueueFrames(bool displayClock,bool vsyncApplied){return vsyncApplied&&!displayClock?2u:1u;}
class FramePacing {
    std::uint64_t origin_=0,slot_=0,missed_=0;
    bool displayClock_=false;
public:
    void configure(bool displayClock,std::uint64_t now){displayClock_=displayClock;reset(now);}
    void reset(std::uint64_t now){origin_=now;slot_=missed_=0;}
    bool displayClock()const{return displayClock_;}
    std::uint64_t deadline()const{return origin_+frameTimeNs(slot_);}
    bool ready(std::uint64_t now)const{return displayClock_||now>=deadline();}
    std::uint64_t missedSlots()const{return missed_;}
    void released(std::uint64_t now){
        if(displayClock_)return;
        ++slot_;
        if(deadline()<=now){
            // Advance past missed host slots, preserving every game field.
            // Never issue a burst of overdue fields to repay a wall-clock debt.
            const auto elapsed=now-origin_;
            auto next=elapsed/1000000000ull*60+(elapsed%1000000000ull)*60/1000000000ull+1;
            if(origin_+frameTimeNs(next)<=now)++next;
            if(next>slot_){missed_+=next-slot_;slot_=next;}
        }
    }
};
}
