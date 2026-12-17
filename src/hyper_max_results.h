#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace alpha::hyper_max_results {
inline constexpr uint32_t orderAddress = 0x35f100;
inline constexpr uint32_t textAddress = 0x35f200;
inline constexpr uint32_t originalTextAddress = 0x1af732;
inline constexpr std::array<uint8_t, 36> order{
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,
    21,22,24,25,26,27,28,29,30,31,32,33,34,35,38,39,36,37
};
// The original counter planes have forty cells per player. Shin Akuma and
// original Cammy already share Akuma/Cammy's records, leaving cells 36/37
// unused. Yun/Ingrid's graft IDs 45/46 would otherwise enter P2's counters.
inline uint32_t recordId(uint32_t id) {
    return id == 45 ? 36 : id == 46 ? 37 : id;
}
inline uint32_t text(uint32_t address) {
    for(unsigned n=0;n<3;++n)
        if(address==0x1af6d8+30*n) return 0x35f700+32*n;
    return address == originalTextAddress ? textAddress : address;
}

inline void install(std::vector<uint8_t>& program) {
    if (program.size() != 0x400000 ||
        !std::all_of(program.begin()+orderAddress,program.begin()+textAddress+0x600,
                     [](uint8_t v){return v==0;}))
        throw std::runtime_error("HYPER MAX result data reservation differs");
    for (unsigned i=0;i<32;++i)
        if (program[(0xc3b70+i)^1] != order[i])
            throw std::runtime_error("HYPER MAX original result order differs");
    std::vector<uint8_t> script;
    uint32_t at=originalTextAddress;
    unsigned records=0, totals=0;
    const auto byte=[&](){return program.at(at++ ^ 1);};
    const auto emit=[&](uint8_t x,uint8_t y,uint8_t colour,const std::string& name,uint8_t end){
        script.insert(script.end(),{x,y,colour});
        script.insert(script.end(),name.begin(),name.end());script.push_back(end);
    };
    for (;;) {
        const uint8_t x=byte(),y=byte(),colour=byte();
        std::string name;uint8_t end;
        while ((end=byte())!=0 && end!=0x7f) name+=char(end);
        if (++records>73) throw std::runtime_error("HYPER MAX result text exceeds original script");
        if (name=="TOTAL WIN ") {
            if (x!=(totals?0x63:0x43) || y!=0x24 || colour!=0x1c)
                throw std::runtime_error("HYPER MAX total row differs");
            constexpr std::array<const char*,4> left{"    EAGLE ","     MAKI ","      YUN ","   INGRID "};
            constexpr std::array<const char*,4> right{"EAGLE     ","MAKI      ","YUN       ","INGRID    "};
            for (unsigned n=0;n<4;++n) emit(x,0x20+4*n,0x1e,(totals?right:left)[n],0x7f);
            emit(x,y+16,colour,name,end);++totals;
        } else emit(x,name=="SELECT"||name=="CONTINUE"||name=="QUIT"?y+16:y,colour,name,end);
        if (!end) break;
    }
    if (records!=73 || totals!=2 || at!=0x1afb20 || script.size()>0x600)
        throw std::runtime_error("HYPER MAX original result text differs");
    for (unsigned i=0;i<order.size();++i) program[(orderAddress+i)^1]=order[i];
    for (unsigned i=0;i<script.size();++i) program[(textAddress+i)^1]=script[i];
    for(unsigned n=0;n<3;++n) {
        const uint32_t source=0x1af6d8+30*n,target=0x35f700+32*n;
        for(unsigned i=0;i<30;++i) program[(target+i)^1]=program[(source+i)^1];
        for(unsigned i:{1u,11u,23u}) {
            if(program[(target+i)^1]!=0x28)
                throw std::runtime_error("HYPER MAX result choice position differs");
            program[(target+i)^1]+=16;
        }
    }
}
}
