#include "../src/native_game.h"
#include <fstream>
#include <iostream>

void need(bool b,const char *why){if(!b)throw std::runtime_error(why);}
uint16_t get16(const uint8_t *p){return p[0]|unsigned(p[1])<<8;}
uint32_t get32(const uint8_t *p){return get16(p)|uint32_t(get16(p+2))<<16;}
int main(int argc,char **argv)try{
    if(argc!=3)return 2;auto assets=std::make_shared<alpha::Assets>(argv[1]);alpha::NativeGame game(assets);auto &m=game.machine();auto &c=m.cpu;
    std::ifstream file(argv[2],std::ios::binary);std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)),{});
    need(data.size()>=12&&std::equal(data.begin(),data.begin()+8,"TRNPOSE1"),"Invalid pose vectors");
    const unsigned count=get32(data.data()+8);need(count==8192&&data.size()==12+count*8,"Incomplete pose vectors");unsigned cases=0;
    for(unsigned i=0;i<count;++i){const auto *v=data.data()+12+i*8;
        for(unsigned flags=0;flags<32;++flags){
            for(unsigned j=0;j<8;++j){c.d[j]=0xABCD0000+j;c.a[j]=0xFF6000+j*16;}
            c.a[4]=0xFF8800;c.a[5]=0xFF8000;c.a[7]=0xFF7000;c.SetSR(0x2700|flags);c.pc=0x93038;
            auto registers=c.d,addresses=c.a;const auto sr=c.SR();
            m.Write8(0xFF4124,v[0]);m.Write16(0xFF891A,get16(v+2));m.Write16(c.a[7],0);m.Write16(c.a[7]+2,0x1234);
            for(unsigned block=0;block<10&&c.pc!=0x1234;++block)c.Run(c.cycles+1,cps2recomp::M68K::Mode::Native);
            need(c.pc==0x1234&&m.Read16(0xFF891A)==get16(v+4),"Native pose differs from original MIPS");
            addresses[7]+=4;need(c.d==registers&&c.a==addresses&&c.SR()==sr,"Pose helper clobbered registers or flags");
            need(m.Read8(0xFF4124)==v[0],"Pose helper modified action");++cases;
        }
    }
    need(!c.interpreted&&!m.soundCpu.interpreted,"Pose helper interpreted game code");
    c.pc=0x93046;c.a[7]=0xFF7000;m.Write16(c.a[7],0);m.Write16(c.a[7]+2,0x1234);
    auto legacy=game.save();alpha::NativeGame restored(assets);restored.load(legacy);
    restored.machine().cpu.Run(restored.machine().cpu.cycles+1,cps2recomp::M68K::Mode::Native);
    need(restored.machine().cpu.pc==0x1234&&restored.machine().cpu.a[7]==0xFF7004,"Legacy pose continuation PC was removed");
    std::cout<<"Training pose helper: "<<cases<<"/262144 native cases; 8192 original-MIPS vectors x 32 CCR values; all 256 actions, 32 input words, all registers and SR preserved. Legacy continuation PC cold restore passed. Interpreters=0,0.\n";
    return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<"\n";return 3;}
