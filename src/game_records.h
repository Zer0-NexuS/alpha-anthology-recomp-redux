#pragma once
#include "../third_party/cps2recomp/machine/machine.h"
#include <array>
#include <span>

namespace alpha {
// Canonical PS2 host-byte order, independent of the 68K bus's word-byte swap.
// Original ro3 save exporter 0x57A2AC..0x57A3C8 and importer 0x579B2C..0x579D94.
struct GameRecords {
    static constexpr unsigned count=174, stride=16, size=count*stride;
    static constexpr uint32_t address=0xFF23C4;
    std::vector<uint8_t> bytes=std::vector<uint8_t>(size);
    bool upper=false,gold=false,alpha1=false,gemfighter=false;
    unsigned rows() const {return alpha1||gemfighter?10:gold?14:upper?210:count;}
    static unsigned byteCount(bool upper=false,bool gold=false,bool alpha1=false,bool gemfighter=false){return alpha1||gemfighter?160:gold?225:(upper?210:count)*stride;}
    static GameRecords capture(const cps2recomp::Machine &,bool upper=false,bool gold=false,bool alpha1=false,bool gemfighter=false);
    void restore(cps2recomp::Machine &) const;
    bool valid() const;
    std::vector<uint8_t> encode(const std::array<uint8_t,32> &identity) const;
    static GameRecords decode(std::span<const uint8_t>,const std::array<uint8_t,32> &identity,bool upper=false,bool gold=false,bool alpha1=false,bool gemfighter=false);
    bool operator==(const GameRecords &)const=default;
};
}
