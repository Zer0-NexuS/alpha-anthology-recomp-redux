#pragma once
#include "../anthology_timing.h"
#include <cstdint>
#include <utility>

namespace alpha::max {
// The game clock is always 59.637405 Hz. Monitor refresh controls scan-out
// only; it must never insert a second game wait or consume idle VBlanks.
class FramePacing {
    std::uint64_t origin_=0,slot_=0,missed_=0,lastPresent_=0;
    bool presented_=false;
public:
    void reset(std::uint64_t now){origin_=now;slot_=missed_=0;}
    std::uint64_t deadline()const{return origin_+gameTimeNs(slot_);}
    bool ready(std::uint64_t now)const{return now>=deadline();}
    std::uint64_t missedSlots()const{return missed_;}
    void released(std::uint64_t now){
        ++slot_;
        if(deadline()<=now){
            auto next=std::uint64_t((static_cast<unsigned __int128>(now-origin_)*gameRateNumerator)/1000000000000000ull)+1;
            if(origin_+gameTimeNs(next)<=now)++next;
            if(next>slot_){missed_+=next-slot_;slot_=next;}
        }
    }
    bool needsPresent(bool fresh,bool paused,bool dirty,std::uint64_t now)const{
        return fresh||dirty||!presented_||(paused&&now-lastPresent_>=16666666);
    }
    void presented(std::uint64_t now){lastPresent_=now;presented_=true;}
};

// Build the complete immutable display image before releasing the guest. Its
// next field can then be prepared while the window thread waits for scan-out.
// GPU requests remain in the window FIFO and execute on the owner thread.
template<class Draw,class Release,class Present>
void presentCompletedFrame(bool releaseNext,Draw&& draw,Release&& release,Present&& present){
    std::forward<Draw>(draw)();
    if(releaseNext)std::forward<Release>(release)();
    std::forward<Present>(present)();
}
}
