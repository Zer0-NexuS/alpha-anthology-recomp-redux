#pragma once
#include <cstdint>
namespace alpha {
/* Same twelve HostKit actions as the collection. The game's own Button
 * Config still decides which move each PSP face/shoulder button performs. */
constexpr uint32_t MaxButtons(uint64_t actions) {
    constexpr uint32_t bits[]{0x20,0x80,0x40,0x10,0x8000,0x1000,0x100,0x4000,0x2000,0x200,8,1};
    uint32_t out=0;
    for(unsigned i=0;i<12;++i)if(actions&(uint64_t(1)<<i))out|=bits[i];
    return out;
}
constexpr uint8_t MaxAnalog(int value) {
    return uint8_t(((int64_t(value)+32768)*255+32767)/65535);
}
}
