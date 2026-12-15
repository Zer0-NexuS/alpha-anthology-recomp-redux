// Primitive types and population-count data for ahead-of-time ARM operations.
// From Flycast/VisualBoyAdvance, GPL-2.0; see upstream arm7_ops.inc.
#pragma once
#include "dream/runtime/aica/arm7.h"
#include <cstdint>
namespace dream::aica {
namespace {
using u32=std::uint32_t;using s32=std::int32_t;
using u16=std::uint16_t;using s16=std::int16_t;
using u8=std::uint8_t;using s8=std::int8_t;
using u64=std::uint64_t;using s64=std::int64_t;
struct NativeBitsSet {
    u8 t[256]{};
    constexpr NativeBitsSet() { for(unsigned i=0;i<256;++i) for(unsigned b=0;b<8;++b) t[i]+=(i>>b)&1; }
};
constexpr NativeBitsSet kBitsSet{};
}
} // namespace dream::aica
