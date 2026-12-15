// Compare the recovered mask and real relocation helper with original PS2 vectors.
// Instruction-level oracle; full native game execution is verified separately.
#include "../third_party/cps2recomp/machine/machine.h"
#include "../third_party/cps2recomp/runtime/game.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace cps2recomp {Game &TheGame(){static Game g;return g;}}
using namespace cps2recomp;
std::vector<uint8_t> read(const char *p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Missing input");return {(std::istreambuf_iterator<char>(f)),{}};}
uint32_t get32(const uint8_t *p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
void need(bool ok,const char *why){if(!ok)throw std::runtime_error(why);}
int main(int argc,char **argv)try{
    if(argc!=3)return 2;RomSet rom;rom.program=read(argv[1]);rom.opcodes=rom.program;
    auto machine=std::make_unique<Machine>(rom);auto &m=*machine;auto &c=m.cpu;
    auto vectors=read(argv[2]);need(vectors.size()>=12&&std::equal(vectors.begin(),vectors.begin()+8,"GPTRMSK1"),"Invalid vector header");
    auto count=get32(vectors.data()+8);need(count==4096&&vectors.size()==12+count*16,"Incomplete vectors");
    unsigned passed=0;
    for(unsigned i=0;i<count;++i){auto v=vectors.data()+12+i*16;
        for(unsigned flags=0;flags<32;++flags){
            for(unsigned r=0;r<8;++r){c.d[r]=0xCAFE1200+r;c.a[r]=0xFF8000+r*256;}
            c.a[0]=get32(v+8);c.a[7]=0xFF7000;c.pc=get32(v);c.SetSR(0x2700|flags);
            unsigned steps=0;while(c.pc!=get32(v+4)&&steps++<150)c.cycles+=c.Step();
            need(c.pc==get32(v+4),"Mask did not return from relocation");
            need(c.a[0]==get32(v+12),"Pointer differs from original PS2 result/relocation");
            need(c.SR()==(0x2700|flags)&&c.a[7]==0xFF7000,"Mask changed flags or stack");
            for(unsigned r=0;r<8;++r)need(c.d[r]==0xCAFE1200+r,"Mask changed data register");
            for(unsigned r=1;r<7;++r)need(c.a[r]==0xFF8000+r*256,"Mask changed another address register");
            ++passed;
        }
    }
    std::cout<<"Gold packed pointers: "<<passed<<"/131072 instruction-level cases; original MIPS vectors, 4 sites x 256 tags x 4 addresses x 32 CCR values. All other registers preserved. Native gameplay is a separate check.\n";return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 3;}
