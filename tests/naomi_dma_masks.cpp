#include "doctest.h"
#include "dma_masks.h"

TEST_CASE("Original NAOMI initialization disables all four DMA startup masks") {
    alpha::naomi::DisabledDmaMasks p;
    for(auto address : {0x005f6940u,0x005f6944u,0x005f6950u,0x005f6954u}) {
        p.write(address,0,4);
        CHECK(p.read(address,4)==0);
        CHECK_THROWS(p.write(address,1,4));
    }
    CHECK(p.disable_writes==4);
}
TEST_CASE("Unsupported DMA arming cannot silently report success") {
    alpha::naomi::DisabledDmaMasks p;
    p.write(0x005f6940,0xffc00000,4);
    p.write(0x005f6944,0xfffffff0,4);
    CHECK(p.read(0x005f6940,4)==0);
    CHECK(p.read(0x005f6944,4)==0);
    CHECK_THROWS(p.write(0x005f6940,0x00200000,4));
    CHECK_THROWS(p.write(0x005f6944,0x8,4));
    CHECK_THROWS(p.write(0x005f6948,0,4));
    CHECK_THROWS(p.write(0x005f6940,0,2));
}
