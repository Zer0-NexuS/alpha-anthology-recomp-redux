#include "../src/naomi/frame_pacing.h"
#include <iostream>
#include <stdexcept>
using namespace alpha::naomi;
static unsigned checks=0;
static void check(bool v){++checks;if(!v)throw std::runtime_error("60 Hz pacing regression");}
int main()try{
    check(sixtyHzVsyncInterval(60)==1);check(sixtyHzVsyncInterval(120)==2);check(sixtyHzVsyncInterval(180)==3);check(sixtyHzVsyncInterval(240)==4);
    check(sixtyHzVsyncInterval(144)==0);check(sixtyHzVsyncInterval(59.94)==0);check(sixtyHzVsyncInterval(75)==0);check(sixtyHzVsyncInterval(0)==0);
    check(presentationQueueFrames(false,true)==2);check(presentationQueueFrames(true,true)==1);check(presentationQueueFrames(false,false)==1);check(presentationQueueFrames(true,false)==1);
    FramePacing clock;constexpr std::uint64_t start=1000000000ull;clock.configure(false,start);
    for(unsigned i=0;i<36000;++i){auto due=start+frameTimeNs(i);check(clock.deadline()==due);check(clock.ready(due));if(i)check(!clock.ready(due-1));clock.released(due);}
    check(clock.deadline()==start+600000000000ull);check(clock.missedSlots()==0);
    // A 50 ms GPU/window stall used to make several overdue fields ready in
    // succession. Retain the next game field, schedule it in a future slot.
    clock.reset(start);clock.released(start);auto late=start+50000000ull;check(clock.ready(late));clock.released(late);check(!clock.ready(late));check(clock.deadline()==start+frameTimeNs(4));check(clock.missedSlots()==2);
    auto due=clock.deadline();clock.released(due+400000);check(!clock.ready(due+400000));check(clock.deadline()==start+frameTimeNs(5));
    // Long suspend and menu resume cannot leave old deadlines to catch up.
    late+=5000000000ull;clock.released(late);check(clock.deadline()>late);clock.reset(late+100);check(clock.ready(late+100));clock.released(late+100);check(!clock.ready(late+100));check(clock.missedSlots()==0);
    // Matched display: VSync owns pacing; a second timer must not postpone a
    // completed field just beyond the next hardware refresh.
    clock.configure(true,start);clock.released(start);check(clock.ready(start+16000000));check(clock.displayClock());
    // Non-matching display or VSync OFF restores an independent 60 Hz clock.
    clock.configure(false,start);clock.released(start);check(!clock.ready(start+16000000));check(clock.ready(start+frameTimeNs(1)));
    std::cout<<"{\"passed\":true,\"checks\":"<<checks<<",\"exact_software_clock_seconds\":600,\"missed_host_slots_do_not_skip_game_fields\":true,\"catch_up_burst\":false,\"matching_display_intervals\":[1,2,3,4],\"hardware_performance_test\":false}\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
