// Native PVR-DMA data path, adapted from Flycast v2.7
// core/hw/pvr/pvr_sb_regs.cpp and register masks from core/hw/holly/sb.cpp.
// GPL-2.0. Completion follows that reference's immediate-copy model;
// this is not a cycle-accurate bus model. Interrupt-triggered starts remain
// guarded by DisabledDmaMasks until their engine wiring is implemented.
#pragma once
#include <array>
#include <cstdint>
#include <stdexcept>
#include "dream/runtime/holly/intc.h"
#include "dream/runtime/sh4/dmac.h"

namespace alpha::naomi {
class PvrDma final : public dream::mem::MmioHandler {
public:
    static constexpr std::uint32_t kBase=0x005f7c00,kEnd=0x005f7c84;
    PvrDma(dream::mem::DcMemory& memory,dream::sh4::Dmac& dmac,dream::holly::Intc& irq)
        : memory_(memory),dmac_(dmac),irq_(irq) {}
    std::uint32_t read(std::uint32_t address,unsigned size) override {
        const auto offset=access(address,size);
        if(offset==0x80)return 0; // PDAPRO is write only.
        return registers_[offset/4];
    }
    void write(std::uint32_t address,std::uint32_t value,unsigned size) override {
        const auto offset=access(address,size);
        switch(offset) {
            case 0:case 4:registers_[offset/4]=value&0x1fffffe0;break;
            case 8:registers_[2]=value&0x00ffffe0;break;
            case 12:case 16:case 20:registers_[offset/4]=value&1;break;
            case 24:if(value&1)start();break;
            case 0x80:protection_=value;break;
        }
    }
    std::uint64_t transfers=0,bytes=0,refused=0;
private:
    dream::mem::DcMemory& memory_;
    dream::sh4::Dmac& dmac_;
    dream::holly::Intc& irq_;
    std::array<std::uint32_t,7> registers_{};
    std::uint32_t protection_=0x7f00;
    static std::uint32_t access(std::uint32_t address,unsigned size) {
        if(size!=4||address<kBase)throw std::runtime_error("invalid PVR-DMA access");
        const auto offset=address-kBase;
        if((offset<=24&&!(offset&3))||offset==0x80)return offset;
        throw std::runtime_error("unmodeled PVR-DMA register");
    }
    void start() {
        registers_[6]=1;
        if(!dmac_.ddt_ready()){++refused;return;}
        const auto vram=registers_[0],ram=registers_[1],length=registers_[2];
        // Refuse unsupported windows before mutating any memory. Preserve
        // NAOMI's high main/VRAM banks instead of applying Dreamcast masks.
        if(ram<0x0c000000||std::uint64_t(ram)+length>0x0c000000+memory_.ram_size()||
           vram<0x04000000||vram>=0x08000000||
           std::uint64_t(vram&0x00ffffff)+length>0x01000000) {
            ++refused;throw std::runtime_error("unsupported PVR-DMA address window");
        }
        for(std::uint32_t offset=0;offset<length;offset+=4) {
            if(registers_[3])memory_.write32(ram+offset,memory_.read32(vram+offset));
            else memory_.write32(vram+offset,memory_.read32(ram+offset));
        }
        dmac_.write(dream::sh4::Dmac::kBase+dream::sh4::Dmac::kSar,ram+length,4);
        dmac_.complete(0);
        registers_[6]=0;++transfers;bytes+=length;
        irq_.raise(dream::holly::Irq::PvrDma);
    }
};
}
