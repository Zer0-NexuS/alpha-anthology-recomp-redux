#include "dream/runtime/mem/dc_memory.h"
#include "doctest.h"

using dream::mem::DcMemory;

TEST_CASE("NAOMI: upper main RAM is distinct, with 32 MiB mirrors") {
    DcMemory m(DcMemory::Hardware::Naomi);
    REQUIRE(m.ram_size() == 32u << 20);
    REQUIRE(m.vram_size() == 16u << 20);
    REQUIRE(m.aram_size() == 8u << 20);
    m.write32(0x8c001000, 0x11223344);
    m.write32(0x8d001000, 0xaabbccdd);
    CHECK(m.read32(0x0c001000) == 0x11223344);
    CHECK(m.read32(0xac001000) == 0x11223344);
    CHECK(m.read32(0xcc001000) == 0x11223344);
    CHECK(m.read32(0x8e001000) == 0x11223344);
    CHECK(m.read32(0x0d001000) == 0xaabbccdd);
    CHECK(m.read32(0xad001000) == 0xaabbccdd);
    CHECK(m.read32(0xcd001000) == 0xaabbccdd);
    CHECK(m.read32(0x8f001000) == 0xaabbccdd);
    m.write32(0x8dd80000, 0x13572468); // Supplied auxiliary section's address.
    CHECK(m.read32(0x8cd80000) == 0);
    CHECK(m.read32(0xadd80000) == 0x13572468);
    m.write64(0x8dfffff8, 0x1020304050607080ull);
    CHECK(m.read64(0xadfffff8) == 0x1020304050607080ull);
    CHECK(m.faults().total() == 0);
}

TEST_CASE("NAOMI: complete VRAM bank mapping is invertible") {
    DcMemory m(DcMemory::Hardware::Naomi);
    const auto size = m.vram_size();
    // Every aligned word maps once; invert mathematically without another 16 MiB buffer.
    for (unsigned a = 0; a < size; a += 4) {
        const auto b = DcMemory::vram_map32(a, size);
        const auto inverse = ((b & 0x7ffff8u) >> 1) | ((b & 4u) ? 0x400000u : 0) | (b & 0x800000u);
        REQUIRE(inverse == a);
        REQUIRE(b <= size - 4);
    }
    m.write32(0xa4000000, 0x11112222);
    m.write32(0xa4800000, 0x33334444);
    CHECK(m.read32(0xa4000000) == 0x11112222);
    CHECK(m.read32(0xa4800000) == 0x33334444);
    m.write32(0xa5800000, 0x55667788);
    CHECK(m.read32(0xa4800000) == 0x55667788);
    m.write32(0xa5400000, 0x12345678);
    CHECK(m.read32(0xa4000004) == 0x12345678);
    m.write32(0xa5080000, 0x99aabbcc);
    CHECK(m.read32(0xa4100000) == 0x99aabbcc);
    CHECK(m.faults().total() == 0);
}

TEST_CASE("NAOMI: full sound RAM is distinct") {
    DcMemory m(DcMemory::Hardware::Naomi);
    for (unsigned bank = 0; bank < 4; ++bank)
        m.write32(0x00800000 + bank * (2u << 20), 0x11220000 + bank);
    for (unsigned bank = 0; bank < 4; ++bank)
        CHECK(m.read32(0xa0800000 + bank * (2u << 20)) == 0x11220000 + bank);
    CHECK(m.faults().total() == 0);
}
