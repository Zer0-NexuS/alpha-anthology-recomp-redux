// NAOMI decrypted-cartridge G1 DMA, adapted from Flycast v2.7
// core/hw/naomi/naomi.cpp and core/hw/holly/sb.cpp (GPL-2.0).
// Uses that reference's 1024-byte blocks and 10 SH-4 cycles/byte timing.
#pragma once
#include <algorithm>
#include <cstdint>
#include <span>
#include <stdexcept>
#include "dream/runtime/holly/intc.h"
#include "dream/runtime/sched/scheduler.h"

namespace alpha::naomi {
class G1Dma final : public dream::mem::MmioHandler {
public:
    static constexpr std::uint32_t kBase=0x005f7400,kEnd=0x005f74fc;
    G1Dma(dream::sched::Scheduler& scheduler,dream::holly::Intc& irq,dream::mem::DcMemory& memory)
        : scheduler_(scheduler),irq_(irq),memory_(memory) {
        event_=scheduler_.add("naomi-g1",[this](std::uint64_t,std::uint64_t){tick();});
    }
    ~G1Dma(){scheduler_.cancel(event_);}
    G1Dma(const G1Dma&)=delete;
    void set_rom_image(std::span<const std::uint8_t> image) {
        if(active_)throw std::runtime_error("cannot replace an active NAOMI cartridge");
        image_=image;
    }
    std::span<const std::uint8_t> rom() const {return image_;}
    std::uint32_t rom_offset=0;
    std::uint64_t transfers=0,bytes=0,cancellations=0;
    std::uint32_t read(std::uint32_t address,unsigned size) override {
        const auto off=offset(address,size);
        switch(off) {
            case 4:return destination_;
            case 8:return length_;
            case 12:return direction_;
            case 20:return enabled_;
            case 24:return active_;
            case 0xb0:return 1; // Flycast v2.7 sb.cpp reset: (0 << 4) | 1.
            case 0xf4:return cursor_;
            case 0xf8:return transferred_;
            default:if(write_only(off))return 0;
        }
        throw std::runtime_error("unmodeled NAOMI G1 register read");
    }
    void write(std::uint32_t address,std::uint32_t value,unsigned size) override {
        const auto off=offset(address,size);
        switch(off) {
            case 4:destination_=value&0x1fffffe0;return;
            case 8:length_=value&0x01ffffff;return;
            case 12:direction_=value&1;return;
            case 20:
                enabled_=value&1;
                if(!enabled_&&active_){active_=false;scheduler_.cancel(event_);++cancellations;}
                return;
            case 24:if(value&1)start();return;
            case 0xb0:case 0xf4:case 0xf8:return; // Read-only status/counters.
            default:if(write_only(off))return;
        }
        throw std::runtime_error("unmodeled NAOMI G1 register write");
    }
private:
    dream::sched::Scheduler& scheduler_;
    dream::holly::Intc& irq_;
    dream::mem::DcMemory& memory_;
    std::span<const std::uint8_t> image_;
    int event_=-1;
    std::uint32_t destination_=0,length_=0,direction_=0,cursor_=0,transferred_=0;
    bool enabled_=false,active_=false;
    static std::uint32_t offset(std::uint32_t address,unsigned size) {
        if(size!=4||address<kBase||address>=kEnd||(address&3))
            throw std::runtime_error("invalid NAOMI G1 access width/address");
        return address-kBase;
    }
    static bool write_only(unsigned off) {
        switch(off) {
            case 0x80:case 0x84:case 0x88:case 0x8c:case 0x90:case 0x94:
            case 0xa0:case 0xa4:case 0xb4:case 0xb8:return true;
            default:return false;
        }
    }
    void start() {
        if(active_||!enabled_)return;
        if(direction_!=1)throw std::runtime_error("NAOMI cartridge DMA writes are unsupported");
        const auto rounded=(std::uint64_t(length_)+31)&~std::uint64_t(31);
        const auto physical=rom_offset&0x1fffffff;
        if(destination_<0x0c000000||std::uint64_t(destination_)+rounded>0x0c000000+memory_.ram_size()||
           std::uint64_t(physical)+rounded>image_.size())
            throw std::runtime_error("NAOMI G1 transfer exceeds supplied cartridge or main RAM");
        active_=true;cursor_=destination_;transferred_=0;++transfers;
        scheduler_.request(event_,std::min(length_,1024u)*10ull);
    }
    void tick() {
        if(!active_)return;
        const auto rounded=(length_+31u)&~31u;
        const auto count=std::min(rounded-transferred_,1024u);
        const auto physical=rom_offset&0x1fffffff;
        if(std::uint64_t(physical)+count>image_.size())
            throw std::runtime_error("NAOMI G1 source changed outside supplied cartridge");
        for(unsigned off=0;off<count;off+=4) {
            const auto p=image_.data()+physical+off;
            const std::uint32_t value=p[0]|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);
            memory_.write32(cursor_+off,value);
        }
        cursor_+=count;rom_offset+=count;transferred_+=count;bytes+=count;
        if(length_<=transferred_) {
            active_=false;irq_.raise(dream::holly::Irq::GdromDma);
        } else scheduler_.request(event_,std::min(length_-transferred_,1024u)*10ull);
    }
};
}
