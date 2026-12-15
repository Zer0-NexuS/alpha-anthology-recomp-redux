#include "doctest.h"
#include "pvr_dma.h"
#include "dream/runtime/system.h"

TEST_CASE("NAOMI PVR-DMA copies high RAM to high VRAM and completes channel zero") {
    dream::System s(dream::mem::DcMemory::Hardware::Naomi);
    dream::sh4::Dmac d(s.memory);
    alpha::naomi::PvrDma p(s.memory,d,s.holly);
    auto w=[&](unsigned off,unsigned v){p.write(p.kBase+off,v,4);};
    for(unsigned i=0;i<64;++i) {
        s.memory.write32(0x0df00000+4*i,0xabcd0000+i);
        s.memory.write32(0x04700000+4*i,0x12340000+i);
    }
    d.write(d.kBase+d.kDmaor,0x8201,4);
    d.write(d.kBase+d.kTcr,64,4);
    w(0,0x04f00000);w(4,0x0df00000);w(8,256);w(12,0);w(20,1);w(24,1);
    for(unsigned i=0;i<64;++i) {
        CHECK(s.memory.read32(0x04f00000+4*i)==0xabcd0000+i);
        CHECK(s.memory.read32(0x04700000+4*i)==0x12340000+i);
    }
    CHECK(d.sar(0)==0x0df00100);CHECK(d.tcr(0)==0);
    CHECK((d.chcr(0)&d.kTe)!=0);
    CHECK(p.read(p.kBase+24,4)==0);
    CHECK(s.holly.raised(dream::holly::Irq::PvrDma));
    CHECK(p.transfers==1);CHECK(p.bytes==256);
    w(0,0x05e00000);w(4,0x0dff0000);w(12,1);
    for(unsigned i=0;i<64;++i)s.memory.write32(0x05e00000+4*i,0xfeed0000+i);
    w(24,1);
    for(unsigned i=0;i<64;++i)CHECK(s.memory.read32(0x0dff0000+4*i)==0xfeed0000+i);
    CHECK(p.transfers==2);
}
TEST_CASE("PVR-DMA masks and refused requests do not signal false completion") {
    dream::System s(dream::mem::DcMemory::Hardware::Naomi);
    dream::sh4::Dmac d(s.memory);
    alpha::naomi::PvrDma p(s.memory,d,s.holly);
    auto w=[&](unsigned off,unsigned v){p.write(p.kBase+off,v,4);};
    w(0,0xffffffff);w(8,0xffffffff);w(20,0xffffffff);
    CHECK(p.read(p.kBase,4)==0x1fffffe0);
    CHECK(p.read(p.kBase+8,4)==0x00ffffe0);
    CHECK(p.read(p.kBase+20,4)==1);
    w(0x80,0x67027f00);CHECK(p.read(p.kBase+0x80,4)==0);
    w(24,1);CHECK(p.refused==1);CHECK(p.transfers==0);
    CHECK_FALSE(s.holly.raised(dream::holly::Irq::PvrDma));
    d.write(d.kBase+d.kDmaor,0x8201,4);
    CHECK_THROWS(w(24,1));
    CHECK(p.transfers==0);
    CHECK_THROWS(p.read(p.kBase+0x20,4));
    CHECK_THROWS(p.write(p.kBase,0,2));
}
