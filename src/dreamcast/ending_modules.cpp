#include "ending_modules.h"
#include "../naomi/native_memory.h"
namespace alpha::dreamcast {
void matching_ending_rewards(dream::Memory& m){
 // Matching Service's original ENDxx init adds this unlock after the common
 // USA init. Keep its signed counter and all four original conditions.
 using namespace alpha::naomi::memory;
 constexpr std::uint32_t state=0x8c1f3158,context=0x8c1f3228,save=0x8c0d33cc;
 if(read8(m,context+69)==0&&read8(m,state+114)==0&&
    static_cast<std::int8_t>(read8(m,state+45))>=7&&read8(m,context+8)==2)
  write16(m,save+62,read16(m,save+62)|1u);
}
}
