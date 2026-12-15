#pragma once
#include <cstdint>
namespace alpha::native_options {
// Gem original OPTION sampler retains raw direction bits. The separate actor
// movement normalizer is not a menu rule. Bit15 is retained here only to derive
// Start edges; original held/pulse words exclude it. Source21DC20 masks confirms
// 0300 and the following original source adds Start8000.
inline uint16_t gemfighterNativeMenuHeld(uint64_t physical){
    return uint16_t(physical&15)|uint16_t((physical&0x70)<<4)
        |uint16_t((physical&0x380)<<5)|((physical&0x400)?0x8000:0);
}
inline uint16_t gemfighterNativeMenuConfirm(uint16_t pressed){return pressed&0x8300;}
}
