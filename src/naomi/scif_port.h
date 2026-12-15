// SH7750 hardware manual 16.2.11: SCSPTR2 pin direction and data register.
// https://www.renesas.com/en/document/mah/sh7750-sh7750s-sh7750r-group-users-manual-hardware
// Only pin control is modeled here. This does not implement the serial FIFOs,
// baud generator or serial interrupts, which retain strict unmapped failures.
#pragma once
#include <cstdint>
#include <optional>
#include <stdexcept>
#include "dream/runtime/mem/dc_memory.h"

namespace alpha::naomi {
class ScifPort final : public dream::mem::MmioHandler {
public:
    static constexpr std::uint32_t kBase=0xffe80020;
    static constexpr std::uint32_t kEnd=kBase+2;
    // External digital pin levels; the isolated diagnostic profile uses zero.
    // Only bits 6 (RTS), 4 (CTS), 0 (RxD) carry pin data.
    std::uint8_t input_pins=0;
    std::uint32_t read(std::uint32_t address,unsigned size) override {
        access(address,size);
        // SPB2DT always reads RxD, even when SPB2IO drives the separate TxD.
        unsigned value=(latch_&0xa2)|(input_pins&1);
        for(unsigned data : {4u,6u})
            value|=((latch_&(2u<<data))?latch_:input_pins)&(1u<<data);
        return value;
    }
    std::optional<bool> tx_gpio_output() const {
        if(!(latch_&2))return std::nullopt;
        return bool(latch_&1);
    }
    void write(std::uint32_t address,std::uint32_t value,unsigned size) override {
        access(address,size);
        latch_=value&0xf3; // Reserved bits 15..8 and 3..2 are not stored.
    }
private:
    std::uint8_t latch_=0;
    static void access(std::uint32_t address,unsigned size) {
        if(address!=kBase||size!=2)throw std::runtime_error("invalid SCSPTR2 access width/address");
    }
};
}
