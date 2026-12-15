// Source-verified repair for the recovery optimizer's mixed-order code tables.
#pragma once
#include "gold_dispatch.h"
#include "../third_party/cps2recomp/runtime/native.h"
#include <algorithm>
#include <stdexcept>

namespace alpha::gold_dispatch {
inline bool apply(cps2recomp::M68K &c,uint32_t pc){
    for(const auto &reader:readers){
        if(reader.pc!=pc)continue;
        const uint32_t index=reader.addressIndex?c.a[reader.index]:c.d[reader.index];
        const uint32_t offset=reader.longIndex?index:uint32_t(int32_t(int16_t(index)));
        const uint32_t address=(c.a[reader.base]+offset+reader.displacement)&0xFFFFFF;
        auto cell=std::lower_bound(std::begin(cells),std::end(cells),address,
            [](const Cell &cell,uint32_t at){return cell.address<at;});
        if(cell==std::end(cells)||cell->address!=address)return false;
        const auto target=cps2recomp::native::R32(c,address);
        if(target!=cell->target)throw std::runtime_error("Gold callback cell differs from original source audit");
        // MOVEA does not change CCR or any data register. These cells already
        // hold the relocated target, so continue at the original final jump,
        // bypassing only the obsolete exchange/relocation wrappers.
        c.a[reader.dest]=target;c.pc=reader.next;c.cycles+=18+2*c.busWait;
        return true;
    }
    return false;
}
}
