#include "doctest.h"
#include "dream/runtime/holly/g2dma.h"
#include "dream/runtime/system.h"

TEST_CASE("NAOMI original G2 trigger configuration and length masks match the reference bus") {
    dream::System s(dream::mem::DcMemory::Hardware::Naomi);
    dream::holly::G2Dma g(s.sched,s.holly,s.memory);
    using G=dream::holly::G2Dma;
    for(unsigned ch=0;ch<4;++ch) {
        g.write(G::kBase+ch*32+G::kTsel,5,4);
        CHECK(g.reg(ch,G::kTsel)==5); // Original Upper initialization table.
        g.write(G::kBase+ch*32+G::kLen,0xffffffff,4);
        CHECK(g.reg(ch,G::kLen)==0x81ffffe0); // Flycast v2.7 sb.cpp.
    }
}

TEST_CASE("NAOMI G2 transfers preserve high main and sound RAM banks") {
    dream::System s(dream::mem::DcMemory::Hardware::Naomi);
    dream::holly::G2Dma g(s.sched,s.holly,s.memory);
    using G=dream::holly::G2Dma;
    auto w=[&](unsigned offset,unsigned value){g.write(G::kBase+offset,value,4);};
    for(unsigned i=0;i<64;++i) {
        s.memory.write32(0x0df00000+4*i,0x51000000+i);
        s.memory.write32(0x0cf00000+4*i,0xabcdef00+i);
        s.memory.write32(0x00900000+4*i,0x76543200+i);
    }
    w(G::kStar,0x0df00000);w(G::kStag,0x00f00000);
    w(G::kLen,0x80000100);w(G::kDir,0);w(G::kEn,1);w(G::kSt,1);
    CHECK(g.reg(0,G::kSt)==1);
    CHECK_FALSE(s.holly.raised(dream::holly::Irq::AicaDma));
    for(unsigned i=0;i<64;++i) {
        CHECK(s.memory.read32(0x00f00000+4*i)==0x51000000+i);
        CHECK(s.memory.read32(0x0cf00000+4*i)==0xabcdef00+i);
        CHECK(s.memory.read32(0x00900000+4*i)==0x76543200+i);
    }
    s.sched.advance(1023);
    CHECK_FALSE(s.holly.raised(dream::holly::Irq::AicaDma));
    s.sched.advance(1);
    CHECK(s.holly.raised(dream::holly::Irq::AicaDma));
    CHECK(g.reg(0,G::kEn)==0);
    CHECK(g.reg(0,G::kSt)==0);
    w(G::kStar,0x0dfffe00);w(G::kStag,0x00f00000);
    w(G::kLen,0x80000100);w(G::kDir,1);w(G::kEn,1);w(G::kSt,1);
    for(unsigned i=0;i<64;++i)CHECK(s.memory.read32(0x0dfffe00+4*i)==0x51000000+i);
    s.sched.advance(1024);
    CHECK(g.transfers==2);
    CHECK(g.bytes==512);
    CHECK(g.refused==0);
}
