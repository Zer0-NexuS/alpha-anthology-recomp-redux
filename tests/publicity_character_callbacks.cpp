// Private native closure regression; never linked into a Windows player.
#include "../src/publicity/game_data.h"
#include "../third_party/publicity-cps2recomp/machine/machine.h"
#include "../third_party/publicity-cps2recomp/runtime/native.h"
#include <cstdio>
#include <cstring>
int main(int argc,char**argv){try{
 if(argc<2)return 2;unsigned returns=0;
 for(bool japan:{false,true}){
  auto rom=alpha::publicity::load(argv[1],japan);cps2recomp::Machine reference(rom),native(rom);
  cps2recomp::NativeFn fn=nullptr;for(size_t n=0;n<cps2recomp::kNativeCode.entryCount;++n)if(cps2recomp::kNativeCode.entries[n].address==0x1bac6)fn=cps2recomp::kNativeCode.entries[n].fn;
  if(!fn)throw std::runtime_error("Missing native character return callback");
  for(unsigned wait:{0u,1u,2u})for(unsigned flags=0;flags<32;++flags){
   reference.Reset();native.Reset();auto&r=reference.cpu;auto&c=native.cpu;
   for(auto*m:{&reference,&native}){m->cpu.pc=0x1bac6;m->cpu.SetSR(0x2700|flags);m->cpu.a[7]=0xfff000;m->cpu.busWait=wait;m->cpu.cycles=0;m->cpu.budget=100000;m->Write16(0xfff000,1);m->Write16(0xfff002,0xbac0);}
   c.cycles=0;const auto expected=r.Step();fn(c);
   if(c.pc!=r.pc||c.pc!=0x1bac0||c.a[7]!=r.a[7]||c.cycles!=r.cycles+expected||c.SR()!=r.SR()||std::memcmp(c.d,r.d,sizeof(c.d))||native.ram!=reference.ram)throw std::runtime_error("Native callback differs from original RTS");
   ++returns;
  }
 }
 std::printf("PUBLICITY_CHARACTER_CALLBACK exact_original_returns=%u passed=1\n",returns);return 0;
}catch(const std::exception&e){std::fprintf(stderr,"%s\n",e.what());return 1;}}
