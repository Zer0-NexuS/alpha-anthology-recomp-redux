#include "../src/native_game.h"
#include <fstream>
#include <iostream>

void need(bool b,const char *why){if(!b)throw std::runtime_error(why);}
uint32_t get32(const uint8_t *p){return unsigned(p[0])|(unsigned(p[1])<<8)|(unsigned(p[2])<<16)|(unsigned(p[3])<<24);}
int main(int argc,char **argv)try{
    if(argc!=3)return 2;auto assets=std::make_shared<alpha::Assets>(argv[1]);alpha::NativeGame game(assets);auto &m=game.machine();auto &c=m.cpu;
    std::ifstream file(argv[2],std::ios::binary);std::vector<uint8_t> vectors((std::istreambuf_iterator<char>(file)),{});
    need(vectors.size()>=12&&std::equal(vectors.begin(),vectors.begin()+8,"TRNDSP01"),"Invalid original MIPS vectors");
    const unsigned count=get32(vectors.data()+8);need(count==1792&&vectors.size()==12+count*12,"Incomplete dispatch vectors");
    unsigned cases=0;
    auto word32=[&](uint32_t at){return uint32_t(m.Read16(at))<<16|m.Read16(at+2);};
    for(unsigned i=0;i<count;++i){const auto *v=vectors.data()+12+i*12;
        for(unsigned flags=0;flags<32;++flags){
            m.Write8(0xFF4124,v[0]);m.Write8(0xFF4125,v[1]);m.Write8(0xFF8924,0xA5);
            c.a[4]=0xFF8800;c.a[5]=0xFF8000;c.a[7]=0xFF7000;c.d[7]=0xABCDA55A;c.SetSR(0x2700|flags);c.pc=0x92EFC;
            c.Run(c.cycles+1,cps2recomp::M68K::Mode::Native);
            need(c.pc==0x92F0A&&c.d[7]==(0xABCD0000u|unsigned(v[0])*2),"Native dispatch selected adjacent byte");
            need(c.a[7]==0xFF6FFC&&word32(c.a[7])==0xABCDA55A&&m.Read8(0xFF8924)==0,"Dispatch register save/setup changed");
            c.Run(c.cycles+1,cps2recomp::M68K::Mode::Native);
            need(c.pc==get32(v+8)&&c.a[7]==0xFF6FF8&&word32(c.a[7])==0x92F12,"Native handler target differs from original MIPS");
            need(m.Read8(0xFF4124)==v[0]&&m.Read8(0xFF4125)==v[1],"Dispatch modified option fields");++cases;
        }
    }
    need(!c.interpreted&&!m.soundCpu.interpreted,"Dispatch interpreted game code");
    std::cout<<"Training action dispatch: "<<cases<<"/57344 native cases; 1792 original-MIPS vectors x 32 CCR values; all seven targets and all adjacent-byte values; source options unchanged. Interpreters=0,0. Handler semantics remain separate.\n";
    return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<"\n";return 3;}
