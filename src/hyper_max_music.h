#pragma once
#include <cstdint>

namespace alpha::hyper_max_music {
inline bool added(unsigned id) {
    return id==0x26 || id==0x27 || id==0x2d || id==0x2e;
}

// The four grafted characters have no row in Hyper's original forty-entry
// music banks. Their IDs must not read an empty row or the next bank. Reuse
// the current arena's original theme, with the selected era bank unchanged.
// Graft-only arenas without a native theme use the other fighter's theme;
// two added fighters on such an arena use the original default (Ryu).
template<class Cpu> uint16_t characterIndex(Cpu& c) {
    const unsigned original=c.d[0]&0xffff;
    if(!added(original) || !added(c.bus.Read8(c.a[4]+0x117)))return original;
    const unsigned stage=c.bus.Read16(0xff8100)/2;
    if(stage<38) {
        if(stage==10)return 23; // Original final-fight character theme.
        if(stage==21)return 10; // Bison's garden uses his character theme.
        return stage;
    }
    const uint32_t other=c.a[4]==0xff8400?0xff8800:0xff8400;
    const unsigned opponent=c.bus.Read8(other+0x117);
    return opponent<38 ? opponent : 0;
}
}
