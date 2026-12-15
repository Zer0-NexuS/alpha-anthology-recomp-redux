// Development-only reader for the pinned original-emulator AICA V59 fixture.
// This is not a shipping save format. Wave RAM and CPU/timer/channel/effect
// execution state are loaded; active beep, CD audio and MIDI are rejected.
#pragma once
#include <algorithm>
#include <bit>
#include <fstream>
#include <stdexcept>
#include <vector>
#include "dream/runtime/aica/state.h"

namespace alpha::naomi::fixture {
struct Sound {
    dream::aica::AicaState state;
    std::vector<std::uint8_t> aram;
    std::uint32_t rtc=0,rtc_write_enable=0;
};
class Reader {
    std::ifstream input;
public:
    explicit Reader(const char* path):input(path,std::ios::binary) {
        if(!input)throw std::runtime_error("missing original AICA state");
        static_assert(std::endian::native==std::endian::little);
    }
    void bytes(void* data,std::size_t size) {
        if(!input.read(static_cast<char*>(data),size))throw std::runtime_error("truncated AICA state");
    }
    template<class T> T value() { T result{};bytes(&result,sizeof result);return result; }
    std::uint32_t u32() { return value<std::uint32_t>(); }
    std::int32_t i32() { return value<std::int32_t>(); }
    std::uint8_t u8() { return value<std::uint8_t>(); }
    bool boolean() { const auto v=u8();if(v>1)throw std::runtime_error("invalid AICA boolean");return v!=0; }
    void end() { if(input.peek()!=std::char_traits<char>::eof())throw std::runtime_error("trailing AICA state"); }
};
inline Sound load(const char* path) {
    Reader r(path);Sound f;auto& s=f.state;auto& a=s.arm;auto& d=s.mixer;
    if(r.u32()!=854)throw std::runtime_error("expected original AICA V59 state");
    a.aica_interr=r.boolean();a.aica_reg_l=r.u32();a.e68k_out=r.boolean();
    a.e68k_reg_l=r.u32();a.e68k_reg_m=r.u32();
    r.bytes(a.registers.data(),49*4);a.nzcv=a.registers[45]>>28;
    a.irq_enable=r.boolean();a.fiq_enable=r.boolean();a.mode=r.i32();
    a.enabled=r.boolean();a.cycle_balance=r.i32();
    r.bytes(d.temp.data(),128*4);r.bytes(d.mems.data(),32*4);r.bytes(d.mixs.data(),16*4);
    d.rbp=r.u32();d.rbl=r.u32();d.mdec_ct=r.u32();
    for(unsigned i=0;i<3;++i){s.timer_left[i]=r.i32();s.timer_step[i]=r.u32();}
    f.aram.resize(0x800000);r.bytes(f.aram.data(),f.aram.size());
    const auto vreg=r.u32(),reset=r.u32();f.rtc_write_enable=r.u32();f.rtc=r.u32();
    if(vreg>255||reset>1||f.rtc_write_enable>1)throw std::runtime_error("invalid AICA reset/control value");
    r.bytes(s.registers.data(),s.registers.size());
    s.registers[0x2c00]=reset;s.registers[0x2c01]=vreg;
    for(auto& c:d.channels) {
        c.sa=r.u32();c.ca=r.u32();c.step=r.u32();c.s0=r.i32();c.s1=r.i32();
        c.looped=r.u8();c.last_quant=r.i32();c.loopstart_quant=r.i32();c.loopstart_prev=r.i32();
        c.in_loop=r.boolean();c.noise=r.u32();c.aeg_value=r.i32();c.aeg_state=r.u32();
        c.feg_value=r.u32();c.feg_state=r.u32();c.feg_prev1=r.i32();c.feg_prev2=r.i32();
        c.feg_fract=r.i32();c.lfo_counter=r.u32();c.lfo_state=r.u8();c.enabled=r.boolean();
    }
    const bool beep=r.boolean();const auto att=r.i32();r.u32();r.i32();
    std::array<std::uint8_t,2352> cdda{};r.bytes(cdda.data(),cdda.size());r.u32();
    const auto midi=r.u32();
    if(beep||att!=256||midi||std::any_of(cdda.begin(),cdda.end(),[](auto v){return v!=0;}))
        throw std::runtime_error("fixture contains unsupported beep/CD/MIDI output");
    r.end();return f;
}
inline dream::aica::Arm7State canonical(dream::aica::Arm7State s) {
    // CPSR and RN_PSR_FLAGS are cached differently by the two hosts. Compare
    // their architectural flags/mode/enables, not the stale cached copies.
    s.registers[16]=(s.nzcv<<28)|s.mode|(s.irq_enable?0:0x80)|(s.fiq_enable?0:0x40);
    s.registers[45]=s.nzcv<<28;
    s.registers[49]=0; // original serializer deliberately excludes scratch
    return s;
}
// Canonical diagnostic comparison, without C++ padding, pointers, counters or
// cached architectural flags. Every execution field in AicaState is retained.
inline std::vector<std::uint32_t> execution_words(const dream::aica::AicaState& s) {
    std::vector<std::uint32_t> out{0x41494331};
    auto add=[&](auto v){out.push_back(static_cast<std::uint32_t>(v));};
    for(auto v:s.registers)add(v);
    for(auto v:s.timer_step)add(v);
    for(auto v:s.timer_left)add(v);
    const auto a=canonical(s.arm);
    for(auto v:a.registers)add(v);
    add(a.nzcv);add(a.irq_enable);add(a.fiq_enable);add(a.enabled);add(a.mode);add(a.cycle_balance);
    add(a.aica_interr);add(a.e68k_out);add(a.aica_reg_l);add(a.e68k_reg_l);add(a.e68k_reg_m);
    for(const auto& c:s.mixer.channels) {
        add(c.sa);add(c.ca);add(c.step);add(c.s0);add(c.s1);add(c.looped);add(c.last_quant);
        add(c.loopstart_quant);add(c.loopstart_prev);add(c.in_loop);add(c.noise);
        add(c.aeg_value);add(c.aeg_state);add(c.feg_value);add(c.feg_state);
        add(c.feg_prev1);add(c.feg_prev2);add(c.feg_fract);add(c.lfo_counter);add(c.lfo_state);add(c.enabled);
    }
    for(auto v:s.mixer.temp)add(v);
    for(auto v:s.mixer.mems)add(v);
    for(auto v:s.mixer.mixs)add(v);
    add(s.mixer.rbp);add(s.mixer.rbl);add(s.mixer.mdec_ct);
    return out;
}
} // namespace alpha::naomi::fixture
