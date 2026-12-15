#include "../src/publicity/game_data.h"
#include "../third_party/publicity-cps2recomp/machine/machine.h"
#include "../third_party/publicity-cps2recomp/runtime/game.h"
#include <set>
#include <cstdio>
int main(int argc,char**argv){try{
    const bool japan=argc>2&&std::string_view(argv[2])=="japan";
    auto rom=alpha::publicity::load(argv[1],japan);cps2recomp::Machine m(rom);
#ifdef PUBLICITY_ORACLE
    {cps2recomp::Machine reference(rom),native(rom);unsigned checks=0;
     for(uint32_t dividend:{0u,1u,0xffffffffu,0x80000000u,0x7fffffffu,0x8000u,0x7fff0000u,0xffff8000u})
      for(uint16_t divisor:std::initializer_list<uint16_t>{0,1,0xffff,0x8000,0x7fff,2,0xfffe}){
        reference.Reset();native.Reset();auto& r=reference.cpu;auto& n=native.cpu;
        r.pc=n.pc=0x52a40;r.d[0]=n.d[0]=dividend;r.d[1]=n.d[1]=divisor;r.SetSR(0x271f);n.SetSR(0x271f);
        auto cycles=r.Step();n.PublicitySignedDivide(0,divisor,0x52a42);
        if(r.d[0]!=n.d[0]||r.SR()!=n.SR()||r.pc!=n.pc||r.a[7]!=n.a[7]||cycles!=n.cycles)throw std::runtime_error("Native signed division differs from original instruction");++checks;
      }
     fprintf(stderr,"PUBLICITY_DIVS_REFERENCE checks=%u passed=1\n",checks);
    }
    m.cpuMode=cps2recomp::M68K::Mode::Blocks;m.soundMode=cps2recomp::Z80::Mode::Blocks;
#else
    m.cpuMode=cps2recomp::M68K::Mode::Native;m.soundMode=cps2recomp::Z80::Mode::Native;
#endif
    m.Reset();m.drawing=false;m.cpu.recording=true;m.soundCpu.recording=true;
    const unsigned frames=argc>3?std::stoul(argv[3]):6000;
    for(unsigned f=0;f<frames;++f){
        m.players[0]=0;
        if(f>=2100&&f<2110)m.players[0]=1<<10;
        if(f>=2300&&f<2310)m.players[0]=1<<4;
        if(f>=2500&&f<2510)m.players[0]=1<<4;
        if(f>=2800&&f%60<10)m.players[0]=(1<<4)|(1<<7);
        m.RunFrame();m.audio.clear();
        if(f%1000==999)fprintf(stderr,"PUBLICITY frame=%u pc=%06x main_interpreted=%llu sound_interpreted=%llu\n",f+1,m.cpu.pc,(unsigned long long)m.cpu.interpreted,(unsigned long long)m.soundCpu.interpreted);
    }
    auto entries=[](const auto& list,const char* path){std::set<unsigned>s(list.begin(),list.end());std::ofstream f(path);for(auto a:s)f<<std::hex<<a<<'\n';};
    entries(m.cpu.newEntries,"cache/publicity/entries.txt");entries(m.soundCpu.newEntries,"cache/publicity/entries.z80.txt");
    fprintf(stderr,"PUBLICITY complete region=%s frames=%u main_interpreted=%llu sound_interpreted=%llu\n",japan?"Japan":"USA",frames,(unsigned long long)m.cpu.interpreted,(unsigned long long)m.soundCpu.interpreted);
    return 0;
}catch(const std::exception&e){fprintf(stderr,"PUBLICITY_ERROR %s\n",e.what());return 1;}}
