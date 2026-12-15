#include "upper_machine.hpp"
#include <array>
#include <cstdio>
extern "C" unsigned upper_block_1f4710(Memory&);
int main(){
  Memory m;ee_state cpu{};std::array<uint8_t,0x4000> scratch{};
  ps2_ram spr{scratch.data(),scratch.size()};cpu.spr=&spr;m.cpu=&cpu;
  uint32_t target=0x10000;
  for(unsigned value=0;value<256;++value){
    std::fill(scratch.begin(),scratch.end(),0);
    m.ram.store<uint32_t>(target+0x20,value);
    std::memcpy(scratch.data()+0x1018,&target,4);
    cpu.r[31].ul64=0xf0000;
    unsigned count=upper_block_1f4710(m);
    if(count!=9||cpu.pc!=0xf0000||m.ram.load<uint8_t>(target+0x20)!=(value&0xfe))return 1;
  }
  std::puts("Hyper generated block matches 256/256 probe values");return 0;
}
