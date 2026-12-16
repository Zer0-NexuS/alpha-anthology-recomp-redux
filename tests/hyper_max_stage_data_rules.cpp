#include "../src/hyper_max_stage_data.h"
#include <stdexcept>
#include <iostream>
struct Cpu {struct Bus {unsigned stage=78,upper=1;unsigned Read16(unsigned at){if(at!=0xff8100)throw std::runtime_error("Unexpected word read");return stage;}unsigned Read8(unsigned at){if(at!=0xff7e10)throw std::runtime_error("Unexpected byte read");return upper;}}bus;};
int main(){Cpu c;unsigned cases=0;auto check=[&](unsigned stage,unsigned upper,unsigned source,unsigned wanted){c.bus.stage=stage;c.bus.upper=upper;if(alpha::hyper_max_stage_data::library(c,source)!=wanted)throw std::runtime_error("Wrong stage library");++cases;};
 for(unsigned stage=0;stage<80;stage+=2){check(stage,1,0x14e8e0,stage==78?0x410000:0x14e8e0);check(stage,1,0x14ebe0,stage==78?0x413b80:0x14ebe0);}
 check(78,0,0x14e8e0,0x14e8e0);check(78,0,0x14ebe0,0x14ebe0);check(78,1,0x654321,0x654321);std::cout<<"Stage library selection: "<<cases<<" cases passed\n";}
