#include <vector>
#include "doctest.h"
#include "cart_ports.h"
#include "dream/runtime/system.h"

TEST_CASE("NAOMI cartridge PIO halfwords and auto increment preserve the original ROM") {
    dream::System s(dream::mem::DcMemory::Hardware::Naomi);
    std::vector<std::uint8_t> rom{0x34,0x12,0x78,0x56,0xbc,0x9a,0xf0,0xde};
    alpha::naomi::G1Dma g(s.sched,s.holly,s.memory);g.set_rom_image(rom);
    alpha::naomi::CartridgePorts p(g);
    CHECK(p.read(p.kBase+20,2)==0xffff);
    CHECK(p.read(p.kBase+8,2)==0x1234);
    CHECK(p.read(p.kBase+8,2)==0x1234);
    p.write(p.kBase,0x8000,2);
    CHECK(p.read(p.kBase+8,4)==0x1234);
    CHECK(p.read(p.kBase+8,2)==0x5678);
    p.write(p.kBase+8,0,2);
    CHECK(rom[4]==0xbc);CHECK(rom[5]==0x9a);
    CHECK(p.read(p.kBase+4,2)==6);
    CHECK(p.read(p.kBase+8,2)==0xdef0);
    CHECK_THROWS(p.read(p.kBase+8,2));
    CHECK(p.read(p.kBase+4,2)==8);
    CHECK(p.ignored_rom_writes==1);
    CHECK_THROWS(p.read(p.kBase+0x7c,2)); // Serial identity is a separate device.
    CHECK_THROWS(p.write(p.kBase,0,1));
}
TEST_CASE("NAOMI cartridge DMA offset ports drive G1 and preserve address flags") {
    dream::System s(dream::mem::DcMemory::Hardware::Naomi);
    std::vector<std::uint8_t> rom(128);
    for(unsigned i=0;i<rom.size();++i)rom[i]=i;
    alpha::naomi::G1Dma g(s.sched,s.holly,s.memory);g.set_rom_image(rom);
    alpha::naomi::CartridgePorts p(g);
    p.write(p.kBase+12,0x4000,2);p.write(p.kBase+16,0x10,2);
    CHECK(g.rom_offset==0x40000010);
    for(auto pair : {std::pair{4u,0x0d000000u},{8u,32u},{12u,1u},{20u,1u},{24u,1u}})
        g.write(g.kBase+pair.first,pair.second,4);
    s.sched.advance(320);
    CHECK(p.read(p.kBase+12,2)==0x4000);
    CHECK(p.read(p.kBase+16,2)==0x30);
    for(unsigned i=0;i<32;++i)CHECK(s.memory.read8(0x0d000000+i)==16+i);
    CHECK(p.read(p.kBase+0x3c,2)==0xffff);
    CHECK(p.read(p.kBase+0x4c,2)==0x7fff);
}
