// The recovered startup writes versus independently executed original MIPS.
#include "../src/native_game.h"
#include <fstream>
#include <iostream>
void need(bool b,const char *s){if(!b)throw std::runtime_error(s);}
unsigned word(const uint8_t *p){return p[0]|unsigned(p[1])<<8|unsigned(p[2])<<16|unsigned(p[3])<<24;}
int main(int argc,char **argv)try{
    if(argc!=3)return 2;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);need(assets->gold,"Gold input required");
    alpha::NativeGame game(assets);auto &m=game.machine();auto &c=m.cpu;
    std::ifstream f(argv[2],std::ios::binary);std::vector<uint8_t> v{std::istreambuf_iterator<char>(f),{}};
    need(v.size()==20+256*4097&&std::equal(v.begin(),v.begin()+8,"GLDSND01"),"Startup vector shape");
    const auto start=word(v.data()+12),end=word(v.data()+16);unsigned cases=0;
    for(unsigned i=0;i<256;++i)for(unsigned flags=0;flags<32;++flags){
        const auto *row=v.data()+20+i*4097;
        for(unsigned n=0;n<4096;++n)m.soundRam[n]=(n*13+row[0])&255;
        for(unsigned r=0;r<8;++r){c.d[r]=0x12345000+r;c.a[r]=0xFF0000+r*256;}
        c.a[5]=0xFF8000;c.a[7]=0xFF7000;c.SetSR(0x2700|flags);c.pc=start;
        auto d=c.d,a=c.a;auto ram=m.ram;ram[0x8087]=0;
        unsigned steps=0;while(c.pc!=end&&steps++<16)c.cycles+=c.Step();
        need(c.pc==end,"Startup escaped segment");
        need(std::equal(std::begin(m.soundRam),std::end(m.soundRam),row+1),"Startup differs from original PS2 shared RAM");
        need(c.d==d&&c.a==a,"Startup changed data/address registers");
        need(m.ram==ram,"Startup changed unrelated main RAM");
        need(c.SR()==(0x2704|(flags&16)),"Startup CLR flags differ");++cases;
    }
    std::cout<<"Gold startup: "<<cases<<"/8192 instruction-level cases match original PS2 writes and untouched shared RAM; all registers preserved; following CLR flags checked. Compiled full-game audio is a separate gate.\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
