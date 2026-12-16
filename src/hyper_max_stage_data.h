#pragma once
#include <cstdint>
namespace alpha::hyper_max_stage_data {
// The graft's $4E arena keeps Hyper's scrolling routine, but its block IDs
// index Upper's larger libraries. Keep original guest timing and tile data;
// select the matching library only for that Upper arena.
template<class Cpu> uint32_t library(Cpu& cpu,uint32_t original) {
    if(cpu.bus.Read16(0xff8100)!=0x4e || !cpu.bus.Read8(0xff7e10))return original;
    if(original==0x14e8e0)return 0x410000;
    if(original==0x14ebe0)return 0x413b80;
    return original;
}
}
