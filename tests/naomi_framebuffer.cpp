#include "doctest.h"
#include "dream/render/framebuffer.h"
#include "dream/runtime/mem/dc_memory.h"

TEST_CASE("NAOMI framebuffer writes land in the 32-bit view of the high VRAM bank") {
    dream::mem::DcMemory m(dream::mem::DcMemory::Hardware::Naomi);
    dream::render::FramebufferInfo f;
    f.address=0xc00000;f.width=3;f.height=1;f.format=dream::render::FramebufferFormat::Rgb565;
    const std::uint32_t rgba[]={0xff0000ff,0xff00ff00,0xffff0000};
    REQUIRE(dream::render::encode_framebuffer(f,rgba,3,1,m.vram(),m.vram_size()));
    CHECK(m.read16(0x05c00000)==0xf800);
    CHECK(m.read16(0x05c00002)==0x07e0);
    CHECK(m.read16(0x05c00004)==0x001f);
    // Independent physical aliases: high bank, then every other 32-bit word.
    CHECK(m.read32(0x04800004)==0x07e0f800);
    CHECK(m.read16(0x0480000c)==0x001f);
    CHECK(m.read32(0x04c00000)==0);
    CHECK(m.read32(0x04400000)==0);
}

TEST_CASE("NAOMI packed 24-bit framebuffer crosses banked word boundaries correctly") {
    dream::mem::DcMemory m(dream::mem::DcMemory::Hardware::Naomi);
    dream::render::FramebufferInfo f;
    f.address=0xc00000;f.width=2;f.height=1;f.format=dream::render::FramebufferFormat::Rgb888;
    const std::uint32_t rgba[]={0xff332211,0xff665544};
    REQUIRE(dream::render::encode_framebuffer(f,rgba,2,1,m.vram(),m.vram_size()));
    CHECK(m.read32(0x05c00000)==0x66112233);
    CHECK(m.read16(0x05c00004)==0x4455);
    // Read path uses original guest writes, not encode's own output.
    m.write32(0x05c00000,0xaabbccdd);m.write16(0x05c00004,0x1234);
    std::vector<std::uint32_t> pixels;
    REQUIRE(dream::render::decode_framebuffer(f,m.vram(),m.vram_size(),pixels));
    CHECK(pixels[0]==0xffddccbb);
    CHECK(pixels[1]==0xffaa3412);
}
