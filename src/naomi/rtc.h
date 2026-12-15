// RTC register behavior follows pinned Flycast v2.7 core/hw/aica/aica_if.cpp
// (GPL-2.0): high/low halfword slots and a write-enable gate closed by high writes.
// The host supplies a captured/persisted counter. No wall-clock lookup occurs
// during deterministic execution. Outer BIOS scheduler phase is not inferred.
#pragma once
#include <cstdint>
#include <stdexcept>
#include "dream/runtime/mem/dc_memory.h"
#include "dream/runtime/sched/scheduler.h"

namespace alpha::naomi {
class Rtc final : public dream::mem::MmioHandler {
public:
    static constexpr std::uint32_t kBase=0x00710000,kEnd=kBase+12;
    static constexpr std::uint64_t kSecond=dream::sched::kSh4Clock;
    struct State {
        std::uint32_t counter=0,write_enable=0;
        std::uint64_t cycles_to_tick=kSecond;
        bool operator==(const State&) const = default;
    };
    explicit Rtc(dream::sched::Scheduler& scheduler):sched_(scheduler) {
        event_=sched_.add("naomi.rtc",[this](std::uint64_t,std::uint64_t) {
            ++counter_;sched_.request(event_,kSecond);
        });
        sched_.request(event_,kSecond);
    }
    State save_state() const {return {counter_,write_enable_,sched_.deadline(event_)-sched_.now()};}
    void restore_state(const State& state) {
        if(state.write_enable>1||state.cycles_to_tick<1||state.cycles_to_tick>kSecond)
            throw std::invalid_argument("invalid RTC execution state");
        counter_=state.counter;write_enable_=state.write_enable;
        sched_.request(event_,state.cycles_to_tick);
    }
    std::uint32_t read(std::uint32_t address,unsigned size) override {
        access(address,size);
        const auto value=address==kBase?counter_>>16:address==kBase+4?counter_&0xffff:0;
        return value&(size==1?0xff:0xffff);
    }
    void write(std::uint32_t address,std::uint32_t value,unsigned size) override {
        access(address,size);value&=size==1?0xff:0xffff;
        if(address==kBase+8)write_enable_=value&1;
        else if(write_enable_) {
            if(address==kBase) {counter_=(counter_&0xffff)|(value<<16);write_enable_=0;}
            else counter_=(counter_&0xffff0000)|value;
        }
    }
private:
    dream::sched::Scheduler& sched_;
    int event_=-1;
    std::uint32_t counter_=0,write_enable_=0;
    static void access(std::uint32_t address,unsigned size) {
        if((address!=kBase&&address!=kBase+4&&address!=kBase+8)||(size!=1&&size!=2&&size!=4))
            throw std::runtime_error("invalid RTC register width/address");
    }
};
}
