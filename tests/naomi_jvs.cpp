#include "jvs.h"
#include "nvram.h"
#include "dream/runtime/system.h"
#include "doctest.h"

namespace {
std::vector<std::uint8_t> packet(alpha::naomi::Jvs& io,std::initializer_list<std::uint8_t> bytes) {
    std::vector<std::uint32_t> args((bytes.size()+3)/4),out;
    std::copy(bytes.begin(),bytes.end(),reinterpret_cast<std::uint8_t*>(args.data()));
    io.raw_handle(0x2086|(args.size()<<24),args.data(),args.size(),out);
    const auto* first=reinterpret_cast<const std::uint8_t*>(out.data());
    return {first,first+out.size()*4};
}
}

TEST_CASE("NAOMI JVS: complete multi-frame reply crosses actual Maple DMA") {
    dream::System sys(dream::mem::DcMemory::Hardware::Naomi);
    dream::maple::Bus bus(sys.sched,sys.holly,sys.memory);
    bus.attach(0,std::make_unique<alpha::naomi::Jvs>());
    auto& m=sys.memory;m.map_mmio(bus.kBase,bus.kEnd,&bus);
    m.write32(0x8c100000,0x80000000);m.write32(0x8c100004,0x8c100100);
    m.write32(0x8c100008,0x2082);
    m.write32(0xa05f6c04,0x8c100000);m.write32(0xa05f6c14,1);m.write32(0xa05f6c18,1);
    CHECK(m.read32(0x8c100100)==0);sys.sched.advance(400000);
    CHECK(m.read32(0x8c100100)==0x07200083);
    CHECK(m.read32(0x8c100120)==0x05200083);
    CHECK(m.read8(0x8c100104)=='3');CHECK(m.read8(0x8c100124)=='N');
    CHECK(bus.no_device==0);CHECK(sys.holly.raised(dream::holly::Irq::MapleDma));
}

TEST_CASE("NAOMI JVS: Free Play cannot be disabled through EEPROM writes or restored state") {
    alpha::naomi::Jvs io;
    for(unsigned i=0;i<128;++i)io.eeprom[i]=i;
    io.enforce_free_play();const auto locked=io.eeprom;
    CHECK(io.eeprom[9]==26);CHECK(io.eeprom[27]==26);
    packet(io,{0xb,9,1,0,0});CHECK(io.eeprom==locked);
    packet(io,{0xb,27,1,0,5});CHECK(io.eeprom==locked);
    // A previously saved non-freeplay choice is repaired before returning data.
    io.eeprom[9]=0;io.eeprom[27]=1;
    auto read=packet(io,{3,0,0,0});REQUIRE(read.size()==132);
    CHECK(io.eeprom==locked);CHECK(read[13]==26);CHECK(read[31]==26);
    auto again=io.eeprom;io.enforce_free_play();CHECK(io.eeprom==again);
}

TEST_CASE("NAOMI JVS: two players and test input stay independent") {
    alpha::naomi::Jvs io;io.inputs={0x8000|0x0200,0x1000|0x0040};
    packet(io,{0x17,0,0,0,0,0,1,3,0x20,2,2});
    const auto read=packet(io,{0x15,0,0,0});
    // Exact protocol: Maple header + 19 bridge bytes + 3 node bytes + JVS.
    REQUIRE(read.size()>=36);CHECK(read[26]==0xe0);CHECK(read[30]==1);
    CHECK(read[31]==0);CHECK(read[32]==0x82);CHECK(read[33]==0);
    CHECK(read[34]==0x10);CHECK(read[35]==0x40);
    io.inputs[0]=0x3000|0xc00;io.inputs[1]=0;
    packet(io,{0x17,0,0,0,0,0,1,3,0x20,2,2});auto neutral=packet(io,{0x15,0,0,0});
    CHECK(neutral[32]==0);CHECK(neutral[33]==0);
    CHECK_THROWS(packet(io,{0x17,0,0,0,0,0,1,250}));
}

TEST_CASE("NAOMI JVS: cold restart locks Free Play and retains unrelated saved bytes") {
    const auto dir=std::filesystem::temp_directory_path()/"alpha-naomi-nvram-test";
    struct Cleanup {std::filesystem::path path;~Cleanup(){std::error_code e;std::filesystem::remove_all(path,e);}} cleanup{dir};
    REQUIRE_FALSE(std::filesystem::exists(dir));
    const auto path=dir/"upper.eeprom";
    alpha::naomi::Jvs first;
    std::array<std::uint8_t,128> seed{};seed[80]=42;
    alpha::naomi::load_eeprom(path,seed,first);
    packet(first,{0xb,9,1,0,0});packet(first,{0xb,80,2,0,93,74});
    alpha::naomi::Jvs next;
    alpha::naomi::load_eeprom(path,seed,next);
    CHECK(next.eeprom[9]==26);CHECK(next.eeprom[27]==26);
    CHECK(next.eeprom[80]==93);CHECK(next.eeprom[81]==74);
    CHECK(next.eeprom==first.eeprom);
    // Reject a truncated save without overwriting it or changing live state.
    std::ofstream(path,std::ios::binary|std::ios::trunc).put('x');
    const auto previous=next.eeprom;
    CHECK_THROWS(alpha::naomi::load_eeprom(path,seed,next));
    CHECK(next.eeprom==previous);CHECK(std::filesystem::file_size(path)==1);
}
