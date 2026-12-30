// Read the original Alpha 2 streaming plan for tiles outside its 384-dot cache.
// Anthology uses swapped pointer halves and tile words. Alpha 2 uses
// plan FF2B50; Gold and Zero 2 Alpha use FF2B90 (verified against live caches).
#pragma once
#include "../third_party/cps2recomp/machine/machine.h"
#include <cstddef>
#include <cstdint>

namespace alpha::alpha2_stage_plan {
inline uint32_t pointer(cps2recomp::Machine& m,uint32_t at){
    return uint32_t(m.Read16(at+2))*65536u+m.Read16(at);
}
inline bool tile(cps2recomp::Machine& m,size_t programBytes,int column,int row,
                 int at,int side,int backgroundShift,uint16_t& code,uint16_t& attributes,
                 uint32_t plan=0xff2b50u){
    constexpr uint32_t plane=0xff8200u;
    const unsigned layout=m.Read8(plane+2);
    const int looks=int(m.Read16(plane+0x12))-side-backgroundShift+at;
    const uint32_t x=uint32_t(column*8+((looks-column*8+256)&~511));
    const uint32_t y=uint32_t(row)*8u;
    unsigned block;
    switch(layout){
    case 2:block=((x&0x300u)>>8)+((y&0x100u)>>6);break;
    case 4:block=((x&0x700u)>>8)+((y&0x100u)>>5);break;
    case 6:block=((x&0x100u)>>8)+((y&0x300u)>>7);break;
    default:return false;
    }
    const unsigned which=m.Read8((plan+block)^1u);
    const uint32_t blocks=pointer(m,plane+0x30),cells=pointer(m,plane+0x34);
    const uint64_t cellAt=uint64_t(blocks)+which*128u+((x&0xe0u)>>1)+((y&0xe0u)>>4);
    if(!blocks||!cells||cellAt+2u>programBytes)return false;
    const uint64_t tileAt=uint64_t(cells)+m.Read16(uint32_t(cellAt))*64u+
        ((((x>>3)&3u)*4u+((y>>3)&3u))*4u);
    if(tileAt+4u>programBytes)return false;
    attributes=m.Read16(uint32_t(tileAt));code=m.Read16(uint32_t(tileAt)+2u);
    return true;
}
}
