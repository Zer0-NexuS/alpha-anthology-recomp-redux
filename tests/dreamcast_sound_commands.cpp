// Original ARM dispatch and pause handler regression; native instructions only.
#include "sound_drivers.h"
#include "dream/runtime/aica/arm7.h"
#include <array>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace dream::aica;
struct Bus final:ArmBus{
    std::vector<std::uint8_t> memory=std::vector<std::uint8_t>(0x200000);
    std::array<std::uint8_t,0x8000> registers{};unsigned writes=0;
    std::uint8_t* aram()noexcept override{return memory.data();}
    std::uint32_t arm_reg_read(std::uint32_t a,unsigned n)override{std::uint32_t v=0;std::memcpy(&v,registers.data()+a,n);return v;}
    void arm_reg_write(std::uint32_t a,std::uint32_t v,unsigned n)override{std::memcpy(registers.data()+a,&v,n);++writes;}
};
static unsigned checks=0;
static void check(bool v){++checks;if(!v)throw std::runtime_error("Original sound-command regression failed at check "+std::to_string(checks));}
static void step(Arm7& a,Arm7::NativeExecutor execute){a.set_reg(RN_PC,a.next_pc()+8);execute(a);}
int main(int argc,char**argv)try{
    if(argc!=2)throw std::runtime_error("usage: sound-commands original-sound-driver");
    Bus bus;std::ifstream file(argv[1],std::ios::binary);file.read(reinterpret_cast<char*>(bus.memory.data()),bus.memory.size());check(file.gcount()==std::streamsize(bus.memory.size()));
    // Explicit fixture: zeroed dynamic queues/work RAM, rather than the reset
    // image's SEGA fill. Original instructions and tables remain unchanged.
    std::fill(bus.memory.begin()+0xb000,bus.memory.begin()+0x14000,0);
    auto execute=alpha::dreamcast::select_sound_driver(bus.memory);Arm7 arm(bus);
    // The user's missing PC is an original command-table branch, not a request
    // to execute any arbitrary RAM instruction.
    arm.set_reg(R15_ARM_NEXT,0x4a20);step(arm,execute);check(arm.next_pc()==0x50e0);
    unsigned branches=0;
    for(auto [base,count]:{std::pair{0x49e4u,64u},std::pair{0x4ae4u,16u},std::pair{0x284u,8u}}){
        for(unsigned i=0;i<count;++i){auto pc=base+i*4;std::uint32_t op;std::memcpy(&op,bus.memory.data()+pc,4);check((op&0xff000000)==0xea000000);
            auto displacement=std::int32_t(op<<8)>>8;arm.set_reg(R15_ARM_NEXT,pc);step(arm,execute);check(arm.next_pc()==std::uint32_t(pc+8+4*displacement));++branches;}
    }
    // Execute the actual pause handler and its original direct callees with a
    // register-backed AICA bus. Return/voice state is checked after completion.
    constexpr auto sentinel=0x1ff000u;arm.set_reg(R15_ARM_NEXT,0x49a4);arm.set_reg(0,15);arm.set_reg(RN_LR,sentinel);arm.set_reg(13,0xb000);
    bool pauseBranch=false;unsigned steps=0;while(arm.next_pc()!=sentinel&&steps++<100000){pauseBranch|=arm.next_pc()==0x4a20;step(arm,execute);}
    if(arm.next_pc()!=sentinel)std::cerr<<"Pause fixture stopped pc="<<std::hex<<arm.next_pc()<<std::dec<<" steps="<<steps<<" writes="<<bus.writes<<'\n';
    check(pauseBranch);
    check(arm.next_pc()==sentinel);check(bus.writes>=48);check(arm.interpreted_instructions==0);check(arm.undefined_ops==0);
    std::cout<<"{\"passed\":true,\"checks\":"<<checks<<",\"dispatch_branches\":"<<branches<<",\"reported_pc\":\"00004a20\",\"pause_handler\":\"000050e0\",\"pause_native_steps\":"<<steps<<",\"aica_register_writes\":"<<bus.writes<<",\"compiled_instructions\":"<<arm.compiled_instructions<<",\"interpreted_instructions\":"<<arm.interpreted_instructions<<",\"graphics_acceptance\":false}\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
