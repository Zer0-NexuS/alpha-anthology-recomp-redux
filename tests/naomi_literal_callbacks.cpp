// Exact original dispatcher -> previously missing callback, including its timer
// rollover. Only the downstream palette/service command boundary is isolated.
#include "dream/runtime/mem/dc_memory.h"
#include "dream/runtime/sh4/abi.h"
#include "dream/runtime/sh4/native_control.h"
#include "native_memory.h"
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace dream;
static unsigned checks=0;static std::vector<std::pair<unsigned,unsigned>> commands;
static void check(bool v){++checks;if(!v)throw std::runtime_error("Literal callback regression failed at check "+std::to_string(checks));}
struct Missing:std::runtime_error{std::uint32_t pc,target;Missing(std::uint32_t p,std::uint32_t t):std::runtime_error("Missing original callback"),pc(p),target(t){}};
struct Hooks:sh4::Hooks{
 void on_poll(sh4::Ctx&,Memory&)override{throw std::runtime_error("Unexpected unit-test interrupt");}
 void on_trapa(sh4::Ctx&,Memory&,std::uint32_t)override{throw std::runtime_error("Unexpected unit-test trap");}
 void on_rte(sh4::Ctx&,Memory&)override{throw std::runtime_error("Unexpected unit-test exception return");}
 void on_untranslated(sh4::Ctx& c,Memory&,std::uint32_t t)override{throw Missing(c.pc,t);}
};
static void command(sh4::Ctx& c,Memory&){commands.emplace_back(c.r[4],c.r[5]);}
int main(int argc,char**argv)try{
    if(argc<2||argc>3)throw std::runtime_error("usage: literal-callbacks original-image [--expect-missing]");
    const bool before=argc==3&&std::string(argv[2])=="--expect-missing";
    std::ifstream f(argv[1],std::ios::binary);std::vector<char> image((std::istreambuf_iterator<char>(f)),{});check(image.size()==4194304);
    mem::DcMemory memory(mem::DcMemory::Hardware::Naomi);memory.prohibit_bios_access=true;
    std::copy(image.begin(),image.end(),memory.ram()+0x21000);alpha::naomi::memory::Scope binding(memory);sh4::native_control::Scope native(true);Hooks hooks;sh4::set_hooks(&hooks);
    const auto object=memory.read32(0x8c0341d8),flags=memory.read32(0x8c0341d4);
    memory.write8(flags+37,0);memory.write8(flags+52,0);
    for(unsigned i=0;i<12*24;++i)memory.write8(object+i,0);
    constexpr unsigned stack=0x8cfe0000,script=0x8ce10000;
    memory.write8(object,1);memory.write32(object+20,0x8c0340b4);
    auto context=[] {sh4::Ctx c{};c.next_event=std::numeric_limits<std::uint64_t>::max();c.r[15]=stack;c.pr=0x8cfff100;for(unsigned i=8;i<=14;++i)c.r[i]=0x12340000+i;return c;};
    if(before){
        check(sh4::find_function(0x8c0340b4,&memory)==nullptr);memory.write8(object+2,2);auto c=context();bool reproduced=false;
        try{sh4::run_guest(c,memory,0x8c03401c);}catch(const Missing& m){check(m.pc==0x8c034042&&m.target==0x8c0340b4);reproduced=true;}
        check(reproduced);std::cout<<"{\"passed\":true,\"pre_fix_crash_reproduced\":true,\"call_site\":\"8c034042\",\"target\":\"8c0340b4\"}\n";return 0;
    }
    check(sh4::find_function(0x8c0340b4,&memory)!=nullptr);
    for(unsigned entry:{0x8c0340ecu,0x8c034108u,0x8c03413au,0x8c03415au,0x8c03416eu})check(sh4::find_function(entry,&memory)!=nullptr);
    static const sh4::FunctionEntry boundary{0x8cff0000,command};sh4::register_functions(&boundary,1);
    memory.write32(0x8c03449c,boundary.address); // explicit unit-test service boundary
    const auto order=memory.read32(0x8c034498),base=memory.read32(0x8c0344a0);
    for(unsigned timer=0;timer<256;++timer){
        commands.clear();memory.write8(object+2,timer);memory.write8(object+4,99);memory.write8(object+5,1);memory.write32(object+8,script);
        memory.write8(script+4,7);memory.write8(script+6,5);memory.write8(script+7,2);
        auto c=context();sh4::run_guest(c,memory,0x8c03401c);
        check(c.r[15]==stack&&c.pr==0x8cfff100);for(unsigned i=8;i<=14;++i)check(c.r[i]==0x12340000+i);
        check(memory.read8(object+2)==(timer==1?7:(timer-1)&255));
        check(memory.read32(object+8)==script+(timer==1?4:0));check(memory.read8(object+4)==(timer==1?5:99));check(memory.read8(object+5)==(timer==1?2:1));
        check(commands.size()==(timer==1?26:0));
        if(timer==1)for(unsigned i=0;i<26;++i){check(commands[i].first==base+(i+5)%26);check(commands[i].second==unsigned(std::int32_t(std::int8_t(memory.read8(order+i)))+32));}
    }
    auto c=context();memory.write8(0x8c0340b4,memory.read8(0x8c0340b4)^1);bool guarded=false;
    try{sh4::run_guest(c,memory,0x8c03401c);}catch(const std::runtime_error& e){guarded=std::string(e.what()).find("identity mismatch")!=std::string::npos;}check(guarded);
    std::cout<<"{\"passed\":true,\"checks\":"<<checks<<",\"original_dispatcher\":\"8c03401c\",\"reported_call_site\":\"8c034042\",\"target\":\"8c0340b4\",\"timer_cases\":256,\"source_identity_guard\":true,\"downstream_service_isolated\":true,\"runtime_interpreter\":false,\"windows_gpu_execution\":false}\n";
    sh4::set_hooks(nullptr);
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
