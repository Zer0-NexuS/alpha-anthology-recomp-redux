#pragma once
#include <cstdint>
#include "runtime.h"
namespace alpha::saturn {
/* Saturn's original six-button order is X/Y/Z (punch), A/B/C (kick).
 * Host action order and player assignments are shared with the collection. */
constexpr std::uint16_t buttons(std::uint64_t actions){
    constexpr std::uint16_t bits[]{ALPHA_SATURN_RIGHT,ALPHA_SATURN_LEFT,ALPHA_SATURN_DOWN,ALPHA_SATURN_UP,
        ALPHA_SATURN_X,ALPHA_SATURN_Y,ALPHA_SATURN_Z,ALPHA_SATURN_A,ALPHA_SATURN_B,ALPHA_SATURN_C,ALPHA_SATURN_START,0};
    std::uint16_t result=0;for(unsigned i=0;i<12;++i)if(actions&(std::uint64_t(1)<<i))result|=bits[i];return result;
}
}
