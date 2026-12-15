#include "doctest.h"
#include "rtc.h"
using Rtc=alpha::naomi::Rtc;

TEST_CASE("RTC gated programming follows original halfword slots") {
    dream::sched::Scheduler sched;Rtc rtc(sched);
    rtc.restore_state({0x12345678,0,Rtc::kSecond});
    rtc.write(Rtc::kBase,0xffff,4);rtc.write(Rtc::kBase+4,0xaaaa,2);
    CHECK(rtc.read(Rtc::kBase,4)==0x1234);CHECK(rtc.read(Rtc::kBase+4,4)==0x5678);
    CHECK(rtc.read(Rtc::kBase,1)==0x34);CHECK(rtc.read(Rtc::kBase+4,1)==0x78);
    rtc.write(Rtc::kBase+8,3,4);
    CHECK(rtc.read(Rtc::kBase+8,4)==0); // write gate is not read back
    rtc.write(Rtc::kBase+4,0xabcdef01,4);
    CHECK(rtc.save_state().counter==0x1234ef01);CHECK(rtc.save_state().write_enable==1);
    rtc.write(Rtc::kBase,0xdeadbeef,4);
    CHECK(rtc.save_state().counter==0xbeefef01);CHECK(rtc.save_state().write_enable==0);
    rtc.write(Rtc::kBase+4,0,4);CHECK(rtc.read(Rtc::kBase+4,2)==0xef01);
    rtc.write(Rtc::kBase+8,2,1);rtc.write(Rtc::kBase,0,1);
    CHECK(rtc.read(Rtc::kBase,2)==0xbeef);
    rtc.write(Rtc::kBase+8,1,1);rtc.write(Rtc::kBase+4,0x1234,1);
    CHECK(rtc.read(Rtc::kBase+4,2)==0x34);
    rtc.write(Rtc::kBase,0x5566,1);CHECK(rtc.read(Rtc::kBase,2)==0x66);
}

TEST_CASE("RTC second boundary rollover and restored phase are deterministic") {
    dream::sched::Scheduler one;Rtc rtc(one);
    rtc.restore_state({0xffffffff,1,Rtc::kSecond});
    one.advance(Rtc::kSecond-1);CHECK(rtc.save_state().counter==0xffffffff);
    one.advance(1);CHECK(rtc.save_state().counter==0);CHECK(rtc.save_state().write_enable==1);
    one.advance(Rtc::kSecond*2+17);CHECK(rtc.save_state().counter==2);
    const auto state=rtc.save_state();CHECK(state.cycles_to_tick==Rtc::kSecond-17);
    dream::sched::Scheduler two;two.advance(12345);Rtc restored(two);restored.restore_state(state);
    one.advance(state.cycles_to_tick-1);two.advance(state.cycles_to_tick-1);
    CHECK(rtc.save_state()==restored.save_state());CHECK(rtc.save_state().counter==2);
    one.advance(1);two.advance(1);
    CHECK(rtc.save_state()==restored.save_state());CHECK(rtc.save_state().counter==3);
}

TEST_CASE("RTC rejects malformed state and unmapped slots without mutation") {
    dream::sched::Scheduler sched;Rtc rtc(sched);rtc.restore_state({1234,0,7});
    const auto valid=rtc.save_state();
    for(auto bad:{Rtc::State{123,2,7},Rtc::State{123,0,0},Rtc::State{123,0,Rtc::kSecond+1}}) {
        CHECK_THROWS_AS(rtc.restore_state(bad),std::invalid_argument);CHECK(rtc.save_state()==valid);
    }
    CHECK_THROWS_AS(rtc.read(Rtc::kBase+2,2),std::runtime_error);
    CHECK_THROWS_AS(rtc.write(Rtc::kBase,0,3),std::runtime_error);
    CHECK(rtc.save_state()==valid);
}
