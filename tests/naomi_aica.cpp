// NAOMI uses 8 MiB sound RAM. Exercise the real CPU/mixer paths across the
// Dreamcast 2 MiB boundary; a high bank must not silently alias low memory.
#include <algorithm>
#include <array>
#include <cstring>
#include "dream/runtime/aica/aica.h"
#include "dream/runtime/system.h"
#include "doctest.h"

namespace {
using A = dream::aica::Aica;
struct Rig {
    dream::System sys{dream::mem::DcMemory::Hardware::Naomi};
    A aica{sys.sched,sys.holly,sys.memory};
    void w(unsigned offset,unsigned value) { aica.write(A::kRegBase+offset,value,4); }
    void word(unsigned address,unsigned value) {
        std::memcpy(sys.memory.aram()+address,&value,4);
    }
    unsigned word(unsigned address) {
        unsigned value;std::memcpy(&value,sys.memory.aram()+address,4);return value;
    }
};
}

TEST_CASE("NAOMI AICA: ARM high-bank instruction fetch and data access") {
    Rig r;
    // mov r0,#0x700000; mov r1,#0xab; str r1,[r0,#0x100];
    // ldr r2,[r0,#0x100]; strb r1,[r0,#0x104]; ldrb r3,[r0,#0x104]; b .
    const std::array<unsigned,7> code{0xe3a00607,0xe3a010ab,0xe5801100,
        0xe5902100,0xe5c01104,0xe5d03104,0xeafffffe};
    std::memcpy(r.sys.memory.aram()+0x600000,code.data(),sizeof code);
    // Low aliases deliberately contain different values, including a halt.
    r.word(0,0xeafffffe);r.word(0x100100,0x12345678);
    r.w(A::kArmRst,0);
    r.aica.arm.set_reg(dream::aica::R15_ARM_NEXT,0x600000);
    r.aica.arm.run(1024);
    CHECK(r.aica.arm.reg(2)==0xab);
    CHECK(r.aica.arm.reg(3)==0xab);
    CHECK(r.word(0x700100)==0xab);
    CHECK(r.word(0x100100)==0x12345678);
    CHECK(r.aica.arm.next_pc()==0x600018);
}

TEST_CASE("NAOMI AICA: PCM and ADPCM high-bank samples match identical low-bank samples") {
    for(unsigned format=0;format<4;++format) {
    CAPTURE(format);
    Rig low,high;
    auto setup=[&](Rig& r,unsigned base) {
        for(unsigned i=0;i<64;++i) {
            const std::int16_t sample=i<32?12000:-12000;
            std::memcpy(r.sys.memory.aram()+base+2*i,&sample,2);
        }
        const auto control=(base>>16)|(1u<<9)|(format<<7);
        r.w(4,base&0xffff);r.w(0,control);
        r.w(8,0);r.w(12,64);r.w(0x10,31);r.w(0x14,31);
        r.w(0x18,0);r.w(0x24,15u<<8);r.w(0x28,1u<<5);
        r.w(0x2800,15);r.w(0,control|(1u<<14)|(1u<<15));
    };
    setup(low,0x1000);setup(high,0x601000);
    int peak=0;
    for(unsigned i=0;i<512;++i) {
        low.aica.sample_tick();high.aica.sample_tick();
        CHECK(high.aica.last_left==low.aica.last_left);
        CHECK(high.aica.last_right==low.aica.last_right);
        peak=std::max(peak,std::abs(static_cast<int>(high.aica.last_left)));
    }
    CHECK(peak>1000);
    CHECK(high.aica.mixer.nonzero_samples>400);
    }
}

TEST_CASE("NAOMI AICA: effects DSP writes the high-bank ring buffer") {
    Rig r;
    r.word(0x600000,0x12341234);r.word(0,0x56785678);
    r.w(0x2804,0xc00); // RBP 0xc00 * 2048 = 0x600000.
    // Step 1: table memory write, address 0, with initial accumulator zero.
    // Zero's AICA DSP float encoding is 0x6000.
    r.w(0x3418,0xc000);
    r.aica.sample_tick();
    CHECK(r.aica.mixer.dsp_running());
    CHECK((r.word(0x600000)&0xffff)==0x6000);
    CHECK(r.word(0)==0x56785678);
}

TEST_CASE("AICA: unsupported sound RAM geometry is rejected") {
    std::array<std::uint8_t,0x8000> registers{};
    std::array<std::uint8_t,16> sound{};
    CHECK_THROWS_AS(dream::aica::Mixer(registers.data(),sound.data(),0),std::invalid_argument);
    CHECK_THROWS_AS(dream::aica::Mixer(registers.data(),sound.data(),0x300000),std::invalid_argument);
}

TEST_CASE("NAOMI AICA: restore resumes CPU, timer phase and active stereo channel") {
    Rig original,resumed;
    original.word(0,0xe2800001); // add r0,r0,#1
    original.word(4,0xeafffffd); // b 0
    for(unsigned i=0;i<128;++i) {
        const std::int16_t sample=i<61?12000:-9000;
        std::memcpy(original.sys.memory.aram()+0x601000+2*i,&sample,2);
    }
    const unsigned control=0x60|(1u<<9);
    original.w(4,0x1000);original.w(0,control);
    original.w(8,0);original.w(12,128);original.w(0x10,31);original.w(0x14,31);
    original.w(0x18,0x135);original.w(0x24,15u<<8);original.w(0x28,1u<<5);
    original.w(0x2800,15);original.w(0,control|(1u<<14)|(1u<<15));
    original.w(A::kTimerA,0x3f0);original.w(A::kArmRst,0);
    for(unsigned i=0;i<137;++i)original.aica.sample_tick();
    const auto saved=original.aica.save_state();
    REQUIRE(original.aica.mixer.active_channels()>0);
    REQUIRE(original.aica.arm.reg(0)>0);
    std::memcpy(resumed.sys.memory.aram(),original.sys.memory.aram(),0x800000);
    resumed.aica.restore_state(saved);
    CHECK(resumed.aica.save_state()==saved);
    unsigned audible=0;
    for(unsigned i=0;i<512;++i) {
        original.aica.sample_tick();resumed.aica.sample_tick();
        CHECK(original.aica.last_left==resumed.aica.last_left);
        CHECK(original.aica.last_right==resumed.aica.last_right);
        audible+=resumed.aica.last_left!=0||resumed.aica.last_right!=0;
    }
    CHECK(audible>400);
    CHECK(original.aica.save_state()==resumed.aica.save_state());
    CHECK(std::memcmp(original.sys.memory.aram(),resumed.sys.memory.aram(),0x800000)==0);
}

TEST_CASE("NAOMI AICA: invalid execution states fail without changing live state") {
    Rig r;const auto before=r.aica.save_state();
    for(unsigned kind=0;kind<5;++kind) {
        auto invalid=before;
        if(kind==0)invalid.arm.mode=0;
        if(kind==1)invalid.arm.registers[dream::aica::R15_ARM_NEXT]=1;
        if(kind==2)invalid.timer_left[1]=0;
        if(kind==3)invalid.mixer.channels[2].aeg_state=5;
        if(kind==4)invalid.arm.enabled=true;
        CHECK_THROWS_AS(r.aica.restore_state(invalid),std::invalid_argument);
        CHECK(r.aica.save_state()==before);
    }
}

TEST_CASE("NAOMI AICA: native program adapter runs once at reset release") {
    Rig r;unsigned releases=0;r.aica.on_arm_release=[&]{++releases;};
    r.w(A::kArmRst,0);CHECK(releases==1);CHECK(r.aica.arm.enabled());
    r.w(A::kArmRst,0);CHECK(releases==1);
    r.aica.write(A::kRegBase+A::kArmRst+1,42,1);CHECK(releases==1);
    r.w(A::kArmRst,1);CHECK(releases==1);CHECK_FALSE(r.aica.arm.enabled());
    r.w(A::kArmRst,0);CHECK(releases==2);
    const auto saved=r.aica.save_state();r.aica.restore_state(saved);CHECK(releases==2);
    r.w(A::kArmRst,1);const auto reset=r.aica.save_state();
    r.aica.on_arm_release=[] {throw std::runtime_error("unknown image");};
    CHECK_THROWS_AS(r.w(A::kArmRst,0),std::runtime_error);CHECK(r.aica.save_state()==reset);
}
