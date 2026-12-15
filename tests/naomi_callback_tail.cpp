// Exact original dispatcher -> omitted callback regression. The callback's
// downstream helper is an explicit test boundary; this is not game-play proof.
#include "dream/runtime/mem/dc_memory.h"
#include "dream/runtime/sh4/abi.h"
#include "dream/runtime/sh4/native_control.h"
#include "native_memory.h"
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>
using namespace dream;
static unsigned completed=0;
static void boundary(sh4::Ctx&,Memory&){++completed;}
static void check(bool v){if(!v)throw std::runtime_error("NAOMI callback regression failed");}
int main(int argc,char**argv)try{
    if(argc!=2)throw std::runtime_error("usage: callback-tail original-image");
    std::ifstream file(argv[1],std::ios::binary);std::vector<char> image((std::istreambuf_iterator<char>(file)),{});
    check(image.size()==4194304);mem::DcMemory memory(mem::DcMemory::Hardware::Naomi);
    std::copy(image.begin(),image.end(),memory.ram()+0x21000);
    alpha::naomi::memory::Scope binding(memory);sh4::native_control::Scope native(true);
    unsigned pointers=0;
    for(std::uint32_t address=0x8c211000;address<0x8c421000;address+=4){
        auto target=memory.read32(address);
        if(!(target&1)&&target>=0x8c021000&&target<0x8c110000){check(sh4::find_function(target,&memory)!=nullptr);++pointers;}
    }
    check(memory.read32(0x8c217f10)==0x8c0bf9d2);
    check(sh4::find_function(0x8c0bf9d2,&memory)!=nullptr);
    static const sh4::FunctionEntry stub{0x8cfff000,boundary};sh4::register_functions(&stub,1);
    // Both outgoing helper calls are isolated. All code up to those calls is
    // original source-backed native code, including caller 8C04D918.
    memory.write32(0x8c0bfa64,stub.address);memory.write32(0x8c0bfa6c,stub.address);
    const auto offset=static_cast<std::int16_t>(memory.read16(0x8c04d94e));
    constexpr std::uint32_t object=0x8cf00000,stack=0x8cfe0000;
    memory.write32(object+offset,0x8c217f10-76);
    for(unsigned path=0;path<2;++path){
        sh4::Ctx c{};c.next_event=std::numeric_limits<std::uint64_t>::max();c.r[4]=object;c.r[15]=stack;
        c.r[14]=0x12345678;c.r[13]=0x87654321;c.pr=0x8cfff100;
        memory.write8(object+59,path?0xff:0);memory.write8(object+61,0);
        sh4::run_guest(c,memory,0x8c04d90c);
        check(completed==path+1);check(c.r[15]==stack);check(c.r[14]==0x12345678);check(c.r[13]==0x87654321);check(c.pr==0x8cfff100);
        if(path){check(memory.read8(object+1)==1);check(memory.read8(object+4)==1);check(memory.read8(object+5)==0);check(memory.read8(object+6)==0);check(memory.read8(object+7)==0);}
    }
    std::cout<<"{\"passed\":true,\"original_dispatcher\":\"8c04d90c\",\"reported_call_site\":\"8c04d918\",\"original_pointer\":\"8c217f10\",\"native_target\":\"8c0bf9d2\",\"resolved_tail_pointers\":"<<pointers<<",\"executed_paths\":2,\"downstream_helper_isolated\":true,\"interpreter\":false}\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
