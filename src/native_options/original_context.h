#pragma once
#include <array>
#include <bit>
#include <cstdint>
#include <functional>
#include <stdexcept>

namespace alpha::native_options {
// Register/data boundary for statically compiled ORIGINAL menu C routines.
// Generated units contain fixed C++ expressions and native control flow.
// No instruction fetch, instruction decoder, interpreter or GPU emulation.
struct Register {uint64_t low=0,high=0;};
struct Context {
    std::array<Register,32> registers{};
    std::array<uint32_t,32> floatingBits{};
    uint64_t multiplyHigh=0,multiplyLow=0;
    uint64_t multiplyHigh1=0,multiplyLow1=0;
    uint32_t pc=0;
    std::function<uint64_t(uint32_t,unsigned)> read;
    std::function<void(uint32_t,uint64_t,unsigned)> write;
    uint64_t get(unsigned n)const{return n?registers[n].low:0;}
    void put(unsigned n,uint64_t v){if(n)registers[n].low=v;}
    static int64_t signed64(uint64_t v){return std::bit_cast<int64_t>(v);}
    static uint64_t sign32(uint32_t v){return uint64_t(int64_t(std::bit_cast<int32_t>(v)));}
    static uint64_t sign16(uint16_t v){return uint64_t(int64_t(std::bit_cast<int16_t>(v)));}
    static uint64_t sign8(uint8_t v){return uint64_t(int64_t(std::bit_cast<int8_t>(v)));}
    uint32_t address(unsigned r,int32_t d)const{return uint32_t(get(r)+uint64_t(int64_t(d)));}
    uint64_t load(uint32_t a,unsigned n){if(!read)throw std::runtime_error("Original native menu data reader is unbound");return read(a,n);}
    void store(uint32_t a,uint64_t v,unsigned n){if(!write)throw std::runtime_error("Original native menu data writer is unbound");write(a,v,n);}
    void loadQuad(unsigned n,uint32_t a){a&=~15u;Register v{load(a,8),load(a+8,8)};if(n)registers[n]=v;}
    void storeQuad(unsigned n,uint32_t a){a&=~15u;store(a,get(n),8);store(a+8,n?registers[n].high:0,8);}
};
}
