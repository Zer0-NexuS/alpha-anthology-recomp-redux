// Legacy decrypted ROM-board ports, reference: Flycast v2.7
// core/hw/naomi/naomi_cart.cpp and naomi_regs.h (GPL-2.0).
// DIMM reads identify an absent DIMM, as in that reference ROM-board profile.
// Serial board identification and multiboard devices are deliberately unmapped.
#pragma once
#include "g1_dma.h"

namespace alpha::naomi {
class CartridgePorts final : public dream::mem::MmioHandler {
public:
    static constexpr std::uint32_t kBase=0x005f7000,kEnd=0x005f7080;
    explicit CartridgePorts(G1Dma& dma):dma_(dma){}
    std::uint64_t rom_reads=0,ignored_rom_writes=0;
    std::uint32_t read(std::uint32_t address,unsigned size) override {
        const auto off=offset(address,size);
        switch(off) {
            case 0:return (pio_>>16)|(auto_increment_?0x8000:0);
            case 4:return pio_&0xffff;
            case 8: {
                const auto physical=pio_&0x1fffffff;const auto rom=dma_.rom();
                if(std::uint64_t(physical)+2>rom.size())throw std::runtime_error("NAOMI PIO exceeds supplied cartridge");
                const auto value=rom[physical]|(std::uint32_t(rom[physical+1])<<8);
                if(auto_increment_)pio_+=2;
                ++rom_reads;return value;
            }
            case 12:return dma_.rom_offset>>16;
            case 16:return dma_.rom_offset&0xffff;
            case 20:return count_&0xffff;
            case 0x3c:case 0x40:case 0x44:case 0x48:return 0xffff;
            case 0x4c:return 0x7fff;
            default:throw std::runtime_error("unmodeled NAOMI cartridge register read");
        }
    }
    void write(std::uint32_t address,std::uint32_t value,unsigned size) override {
        const auto off=offset(address,size);value&=0xffff;
        switch(off) {
            case 0:auto_increment_=(value&0x8000)!=0;pio_=(pio_&0xffff)|((value&0x7fff)<<16);return;
            case 4:pio_=(pio_&0xffff0000)|value;return;
            case 8:++ignored_rom_writes;if(auto_increment_)pio_+=2;return;
            case 12:dma_.rom_offset=(dma_.rom_offset&0xffff)|((value&0x7fff)<<16);return;
            case 16:dma_.rom_offset=(dma_.rom_offset&0xffff0000)|value;return;
            case 20:count_=value;return;
            case 0x3c:case 0x40:case 0x44:case 0x48:case 0x4c:case 0x68:return; // Absent DIMM / board LEDs.
            default:throw std::runtime_error("unmodeled NAOMI cartridge register write");
        }
    }
private:
    G1Dma& dma_;
    std::uint32_t pio_=0,count_=0xffff;
    bool auto_increment_=false;
    static std::uint32_t offset(std::uint32_t address,unsigned size) {
        if((size!=2&&size!=4)||address<kBase||address>=kEnd||(address&3))
            throw std::runtime_error("invalid NAOMI cartridge access width/address");
        return address-kBase;
    }
};
}
