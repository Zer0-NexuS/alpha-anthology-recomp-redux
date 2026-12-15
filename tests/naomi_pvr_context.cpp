#include "doctest.h"
#include "dream/runtime/system.h"
#include "dream/runtime/pvr/core.h"

namespace {
struct ContextRig {
    dream::System sys{dream::mem::DcMemory::Hardware::Naomi};
    dream::pvr::Core pvr{sys.sched,sys.holly,sys.spg,sys.memory};
    std::vector<std::uint32_t> rendered;
    ContextRig() { pvr.on_render=[&](const auto& words){rendered=words;}; }
    void w(unsigned off,unsigned v) { pvr.write(pvr.kRegBase+off,v,4); }
    void parameter(unsigned addr,unsigned v) {sys.memory.write32(0x05000000|addr,v);}
    void region(unsigned addr,unsigned opb,bool transparent=false,bool leading_empty=false) {
        w(pvr.kRegionBase,addr);w(0x7c,1u<<21);
        if(leading_empty) {
            parameter(addr,0);
            for(unsigned i=4;i<24;i+=4)parameter(addr+i,0x80000000);
            addr+=24;
        }
        parameter(addr,0x80000000);
        for(unsigned i=4;i<24;i+=4)parameter(addr+i,0x80000000);
        parameter(addr+(transparent?12:4),opb);
    }
    void init(unsigned ol,unsigned isp,unsigned marker,bool transparent=false) {
        w(pvr.kTaOlBase,ol);w(pvr.kTaIspBase,isp);
        w(pvr.kTaAllocCtrl,transparent?0x200:2);
        w(pvr.kTaListInit,0x80000000);
        const unsigned words[8]={0x80000000,marker,0,0,0,0,0,0};
        pvr.write_burst(pvr.kFifoBase,words);
    }
};
}

TEST_CASE("NAOMI render selects the completed OPB context while TA builds the other buffer") {
    ContextRig r;
    r.region(0x1000,0x900000);
    r.init(0x900000,0x800000,0xaabbccdd);
    r.region(0x2000,0x500000);
    r.init(0x500000,0x400000,0x11223344);
    CHECK(r.sys.memory.read32(0x05900000)==0x900000);
    CHECK(r.sys.memory.read32(0x05500000)==0x500000);
    r.w(r.pvr.kRegionBase,0x1000);
    r.w(r.pvr.kParamBase,0x800000);
    r.w(r.pvr.kStartRender,1);
    REQUIRE(r.rendered.size()==8);
    CHECK(r.rendered[1]==0xaabbccdd);
    CHECK(r.pvr.ta.stream[1]==0x11223344);
    CHECK(r.pvr.last_render_context==0x900000);
    CHECK(r.pvr.missing_render_contexts==0);
    r.w(r.pvr.kRegionBase,0x2000);
    r.w(r.pvr.kStartRender,1);
    REQUIRE(r.rendered.size()==8);
    CHECK(r.rendered[1]==0x11223344);
    CHECK(r.pvr.ta.stream.empty());
}

TEST_CASE("NAOMI TA soft reset and continuation preserve completed parameters") {
    ContextRig r;
    r.region(0x1000,0x900000);
    r.init(0x900000,0x800000,0xaabbccdd);
    r.w(r.pvr.kSoftReset,1);
    CHECK(r.pvr.ta.stream.size()==8);
    r.w(r.pvr.kTaListCont,0);
    CHECK(r.pvr.ta.stream.empty());
    CHECK(r.pvr.ta.captured_stream().size()==8);
    r.w(r.pvr.kStartRender,1);
    REQUIRE(r.rendered.size()==8);
    CHECK(r.rendered[1]==0xaabbccdd);
}

TEST_CASE("NAOMI first replacement chunk overwrites a restarted TA context") {
    ContextRig r;
    r.region(0x1000,0x900000);
    r.init(0x900000,0x800000,0xaabbccdd);
    r.init(0x900000,0x800000,0x11223344);
    r.w(r.pvr.kStartRender,1);
    REQUIRE(r.rendered.size()==8);
    CHECK(r.rendered[1]==0x11223344);
}

TEST_CASE("NAOMI region skips empty first tile and selects a translucent-only context") {
    ContextRig r;
    r.region(0x1000,0x900000,true,true);
    r.init(0x900000,0x800000,0xaabbccdd,true);
    r.w(r.pvr.kStartRender,1);
    REQUIRE(r.rendered.size()==8);
    CHECK(r.rendered[1]==0xaabbccdd);
    CHECK(r.pvr.last_render_context==0x900000);
    CHECK(r.pvr.missing_render_contexts==0);
}

TEST_CASE("NAOMI missing display context never substitutes the current build buffer") {
    ContextRig r;
    r.region(0x1000,0x900000);
    r.init(0x900000,0x800000,0xaabbccdd);
    r.parameter(0x900000,0xabcdef);
    r.w(r.pvr.kStartRender,1);
    CHECK(r.rendered.empty());
    CHECK(r.pvr.ta.stream.size()==8);
    CHECK(r.pvr.missing_render_contexts==1);
}
