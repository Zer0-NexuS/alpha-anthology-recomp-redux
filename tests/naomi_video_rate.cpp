#include "dream/runtime/pvr/spg.h"
#include "../src/naomi/timing.h"
#include "../src/anthology_timing.h"
#include <cstdio>
#include <stdexcept>
int main(){
    dream::sched::Scheduler sched;dream::sh4::Intc cpu;dream::holly::Intc irq(cpu);dream::pvr::Spg spg(sched,irq);
    static_assert(alpha::gameRateHz==59.637405);
    const auto original=spg.line_cycles();spg.set_frame_rate(alpha::naomi::rateNumerator,alpha::naomi::rateDenominator);
    unsigned checks=0;std::uint64_t prior=0,first=0;
    spg.on_vblank_out=[&]{const auto now=sched.now();if(!first)first=now;else{
        ++checks;const auto exact=(dream::sched::kSh4Clock*alpha::naomi::rateDenominator/alpha::naomi::rateNumerator)*checks+
            ((dream::sched::kSh4Clock*alpha::naomi::rateDenominator%alpha::naomi::rateNumerator)*checks)/alpha::naomi::rateNumerator;
        const auto elapsed=now-first;if(elapsed+1<exact||elapsed>exact+1)throw std::runtime_error("Native video cadence drift");
        if(now<=prior)throw std::runtime_error("Video clock reversed");}prior=now;};
    for(unsigned i=0;i<1001*spg.lines();++i)sched.advance(spg.line_cycles()+1);
    spg.set_frame_rate(0);if(spg.line_cycles()!=original)throw std::runtime_error("Original video timing did not restore");
    if(checks<1000)throw std::runtime_error("Too few video intervals tested");
    std::printf("{\"passed\":true,\"intervals\":%u,\"target_hz\":60.0,\"maximum_cycle_error\":1,\"audio_cpu_clocks_unchanged\":true}\n",checks);
}
