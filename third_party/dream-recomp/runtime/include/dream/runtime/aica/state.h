// Pointer-free AICA execution state for deterministic boot-state restoration.
// Wave RAM and the outer scheduler deadline are stored separately by the host.
#pragma once
#include <array>
#include <cstdint>

namespace dream::aica {
struct Arm7State {
    bool operator==(const Arm7State&) const = default;
    std::array<std::uint32_t,50> registers{};
    std::uint32_t nzcv=0;
    bool irq_enable=true,fiq_enable=false,enabled=false;
    int mode=0x13,cycle_balance=0;
    bool aica_interr=false,e68k_out=false;
    std::uint32_t aica_reg_l=0,e68k_reg_l=0,e68k_reg_m=0;
};
struct ChannelState {
    bool operator==(const ChannelState&) const = default;
    std::uint32_t sa=0,ca=0,step=0;
    std::int32_t s0=0,s1=0;
    std::uint8_t looped=0;
    std::int32_t last_quant=127,loopstart_quant=0,loopstart_prev=0;
    bool in_loop=false;
    std::uint32_t noise=0;
    std::int32_t aeg_value=0;
    std::uint32_t aeg_state=0,feg_value=0,feg_state=0;
    std::int32_t feg_prev1=0,feg_prev2=0,feg_fract=0;
    std::uint32_t lfo_counter=0;
    std::uint8_t lfo_state=0;
    bool enabled=false;
};
struct MixerState {
    bool operator==(const MixerState&) const = default;
    std::array<ChannelState,64> channels{};
    std::array<std::int32_t,128> temp{};
    std::array<std::int32_t,32> mems{};
    std::array<std::int32_t,16> mixs{};
    std::uint32_t rbp=0,rbl=0,mdec_ct=0;
};
struct AicaState {
    bool operator==(const AicaState&) const = default;
    std::array<std::uint8_t,0x8000> registers{};
    std::array<int,3> timer_step{1,1,1},timer_left{1,1,1};
    Arm7State arm;
    MixerState mixer;
};
} // namespace dream::aica
