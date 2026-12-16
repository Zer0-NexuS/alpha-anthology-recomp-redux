#include "../src/hyper_result_cue.h"
#include <cstdint>
#include <iostream>
struct Board {unsigned main=2,sub=4,part=6,phase=10,mode=1,com[2]={0,1};int hp[2]={46,144};
 uint16_t Read16(unsigned a){if(a==0xff8000)return main;if(a==0xff8004)return sub;if(a==0xff8008)return part;if(a==0xff800c)return phase;if(a==0xff8450)return uint16_t(hp[0]);if(a==0xff8850)return uint16_t(hp[1]);return 0;}
 uint8_t Read8(unsigned a){return a==0xff4201?mode:a==0xff4311?com[0]:a==0xff4310?com[1]:0;}
};
int main(){unsigned count=0,fail=0;auto test=[&](const char *name,Board b,unsigned requested,unsigned expected){auto actual=alpha::hyperResultCue(uint16_t(requested),b);++count;if(actual!=expected){++fail;std::cerr<<name<<" expected="<<std::hex<<expected<<" actual="<<actual<<std::dec<<'\n';}};
 for(unsigned human=0;human<2;++human){Board b;b.com[human]=0;b.com[1-human]=1;
  b.hp[human]=46;b.hp[1-human]=144;test("timeout loss",b,0x112,0x113);
  b.hp[human]=-1;test("KO loss",b,0x112,0x113);
  b.hp[human]=144;b.hp[1-human]=0;test("KO win",b,0x113,0x112);
  b.hp[1-human]=46;test("timeout win",b,0x113,0x112);
  b.hp[human]=b.hp[1-human]=46;test("tied life",b,0x112,0x112);
  b.hp[human]=b.hp[1-human]=0;test("double KO",b,0x113,0x113);
 }
 Board b;for(unsigned c:{0u,1u}){b.com[0]=b.com[1]=c;test("equal control modes",b,0x112,0x112);}b=Board{};
 for(unsigned gate=0;gate<6;++gate){auto other=b;if(gate==0)other.main=4;if(gate==1)other.sub=2;if(gate==2)other.part=4;if(gate==3)other.phase=4;if(gate==4)other.mode=0;test("unrelated scene or cue",other,gate==5?0x117:0x112,gate==5?0x117:0x112);}
 std::cout<<"CUE_RULES cases="<<count<<" failures="<<fail<<'\n';return fail?1:0;
}
