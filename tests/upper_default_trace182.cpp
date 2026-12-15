// Read-only original input timeline trace; no game setting or RAM assistance.
#include "../src/native_game.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
int main(int argc,char**argv)try{
 if((argc!=2&&argc!=3)||sodium_init()<0)return 2;std::filesystem::path root=argv[1];auto a=std::make_shared<alpha::Assets>(root/"build/runtime/upper");alpha::NativeGame g(a);g.machine().drawing=false;
 std::map<unsigned,rhk::net::Pads> events;std::ifstream file(root/"tests/upper_reference_inputs/0.txt");std::string line;while(std::getline(file,line)){std::istringstream s(line);unsigned f;uint64_t p,q;if(s>>f>>std::hex>>p>>q)events[f]={p,q};}if(argc==3)events[501]={0,0};rhk::net::Pads pads{};
 for(unsigned f=0;f<1200;++f){if(auto it=events.find(f);it!=events.end())pads=it->second;g.step(pads);if(f%10==0&&f>=350){auto&m=g.machine();std::cout<<f<<" mode="<<m.Read16(0xff8000)<<','<<m.Read16(0xff8004)<<','<<m.Read16(0xff8008)<<','<<m.Read16(0xff800c)<<" chars="<<unsigned(m.Read8(0xff8503))<<','<<unsigned(m.Read8(0xff8903))<<" computer="<<unsigned(m.Read8(0xff8524))<<','<<unsigned(m.Read8(0xff8924))<<" random="<<unsigned(m.Read8(0xff843e))<<','<<unsigned(m.Read8(0xff883e))<<" actors="<<m.Read16(0xff8400)<<','<<m.Read16(0xff8404)<<','<<m.Read16(0xff8408)<<'/'<<m.Read16(0xff8800)<<','<<m.Read16(0xff8804)<<','<<m.Read16(0xff8808)<<" scalars=";for(auto at:alpha::UpperOptions::addresses)std::cout<<unsigned(m.Read8(at))<<',';std::cout<<" pads="<<std::hex<<pads.p1<<','<<pads.p2<<std::dec<<'\n';}}
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
