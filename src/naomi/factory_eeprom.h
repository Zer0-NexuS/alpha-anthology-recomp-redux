#pragma once
#include "jvs.h"
#include "language.h"
namespace alpha::naomi {
inline std::array<std::uint8_t,128> make_factory_eeprom(GameLanguage language){
    // Fixed board/game factory settings, not a BIOS or saved machine state.
    // The two board records and two game records retain independent CRCs.
    constexpr std::uint8_t board[]={0x86,0xcd,0x10,0x42,0x43,0x59,0x30,9,0x10,26,1,1,1,0,0x11,0x11,0x11,0x11};
    constexpr std::uint8_t game[]={0x30,0x59,0x43,0x42,0,1,0,1,0,1,1,1,0,0,1,0,0,0,1,1,1,1,0,0};
    std::array<std::uint8_t,128> out{};
    for(unsigned base:{0u,18u})std::copy(std::begin(board),std::end(board),out.begin()+base);
    for(unsigned base:{36u,40u}){out[base]=0xbe;out[base+1]=0x1f;out[base+2]=0x18;out[base+3]=0x18;}
    for(unsigned record=0;record<2;++record){const unsigned base=44+record*24,header=36+record*4;
        std::copy(std::begin(game),std::end(game),out.begin()+base);
        // The original configuration validator compares this record country
        // with the active system-info country. A Japanese record on an English
        // first launch resets the RAM settings and disables the VM kit until
        // another boot, even though the repaired EEPROM is already saved.
        out[base+4]=language==GameLanguage::English?1:0;const auto crc=Jvs::game_crc(out.data()+base);
        out[header]=crc[0];out[header+1]=crc[1];
    }
    return out;
}
}
