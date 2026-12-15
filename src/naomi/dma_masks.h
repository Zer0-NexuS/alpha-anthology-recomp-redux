// Holly DMA startup masks, reference: Flycast v2.7 core/hw/holly/sb.cpp.
// Normal masks use 22 bits; external masks use 4. This bounded bring-up
// profile supports disabled triggers. Arming an unconnected DMA engine faults.
#pragma once
#include <array>
#include <cstdint>
#include <stdexcept>
#include "dream/runtime/mem/dc_memory.h"

namespace alpha::naomi {
class DisabledDmaMasks final : public dream::mem::MmioHandler {
public:
    static constexpr std::uint32_t kBase=0x005f6940,kEnd=0x005f6958;
    std::uint32_t read(std::uint32_t address,unsigned size) override {
        access(address,size);return 0;
    }
    void write(std::uint32_t address,std::uint32_t value,unsigned size) override {
        const auto mask=access(address,size);
        if(value&mask)throw std::runtime_error("DMA interrupt trigger engine is not connected");
        ++disable_writes;
    }
    unsigned disable_writes=0;
private:
    static std::uint32_t access(std::uint32_t address,unsigned size) {
        if(size!=4)throw std::runtime_error("invalid DMA startup mask width");
        switch(address) {
            case 0x005f6940:case 0x005f6950:return 0x003fffff;
            case 0x005f6944:case 0x005f6954:return 0xf;
            default:throw std::runtime_error("invalid DMA startup mask address");
        }
    }
};
}
