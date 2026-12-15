#include <vector>
#include "doctest.h"
#include "g1_dma.h"
#include "dream/runtime/system.h"

TEST_CASE("NAOMI G1 streams timed blocks into high main RAM and rounds the tail") {
    dream::System s(dream::mem::DcMemory::Hardware::Naomi);
    std::vector<std::uint8_t> rom(4096);
    for(unsigned i=0;i<rom.size();++i)rom[i]=(i*37+i/256)&255;
    alpha::naomi::G1Dma g(s.sched,s.holly,s.memory);g.set_rom_image(rom);
    auto w=[&](unsigned off,unsigned value){g.write(g.kBase+off,value,4);};
    auto r=[&](unsigned off){return g.read(g.kBase+off,4);};
    CHECK(r(0xb0)==1);
    w(4,0x0d000000);w(8,2065);w(12,1);w(20,1);w(24,1);
    CHECK(r(24)==1);CHECK(r(0xf8)==0);
    s.sched.advance(10239);CHECK(r(0xf8)==0);
    s.sched.advance(1);CHECK(r(0xf8)==1024);CHECK(r(24)==1);
    s.sched.advance(10240);CHECK(r(0xf8)==2048);
    CHECK_FALSE(s.holly.raised(dream::holly::Irq::GdromDma));
    s.sched.advance(169);CHECK(r(24)==1);
    s.sched.advance(1);CHECK(r(24)==0);CHECK(r(0xf8)==2080);
    CHECK(r(0xf4)==0x0d000820);CHECK(g.rom_offset==2080);
    CHECK(s.holly.raised(dream::holly::Irq::GdromDma));
    for(unsigned i=0;i<2080;++i) {
        CHECK(s.memory.read8(0x0d000000+i)==rom[i]);
        CHECK(s.memory.read8(0x0c000000+i)==0);
    }
    CHECK(g.transfers==1);CHECK(g.bytes==2080);
}
TEST_CASE("NAOMI G1 cancellation preserves partial progress without a completion IRQ") {
    dream::System s(dream::mem::DcMemory::Hardware::Naomi);
    std::vector<std::uint8_t> rom(4096,0x5a);
    alpha::naomi::G1Dma g(s.sched,s.holly,s.memory);g.set_rom_image(rom);
    auto w=[&](unsigned off,unsigned value){g.write(g.kBase+off,value,4);};
    w(4,0x0dfff000);w(8,2048);w(12,1);
    w(24,1);CHECK(g.transfers==0); // Disabled start is ignored.
    w(20,1);w(24,1);w(24,1);CHECK(g.transfers==1); // Busy start is ignored.
    s.sched.advance(10240);w(20,0);s.sched.advance(50000);
    CHECK(g.cancellations==1);CHECK(g.bytes==1024);
    CHECK(s.memory.read32(0x0dfff000)==0x5a5a5a5a);
    CHECK(s.memory.read32(0x0dfff400)==0);
    CHECK_FALSE(s.holly.raised(dream::holly::Irq::GdromDma));
    w(20,1);g.rom_offset=4000;CHECK_THROWS(w(24,1));
    g.rom_offset=0;w(4,0x0dffffe0);CHECK_THROWS(w(24,1));
    w(4,0x0d000000);w(12,0);CHECK_THROWS(w(24,1));
    CHECK_THROWS(g.read(g.kBase+0x10,4));
    CHECK_THROWS(g.write(g.kBase+4,0,2));
}
