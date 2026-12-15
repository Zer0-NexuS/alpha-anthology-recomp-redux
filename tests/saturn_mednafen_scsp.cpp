// Developer-only independent sound reference. Original Mednafen DSP/slot code
// is included unchanged. This executable is never linked into the player.
#include <mednafen/mednafen.h>
#include "ss.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#define private public
namespace MDFN_IEN_SS {
#include "scsp.h"
static void SCSP_SoundIntChanged(SS_SCSP*, unsigned) {}
static void SCSP_MainIntChanged(SS_SCSP*, bool) {}
#include "scsp.inc"
}
#undef private
int main(int argc,char **argv){
 using namespace Mednafen;using namespace MDFN_IEN_SS;
 if(argc!=3)return 2;std::ifstream input(argv[1],std::ios::binary);char magic[8];input.read(magic,8);if(std::memcmp(magic,"ASCSP001",8))return 2;
 uint16 regs[2048];uint8 ram[524288];input.read(reinterpret_cast<char*>(regs),sizeof(regs));input.read(reinterpret_cast<char*>(ram),sizeof(ram));if(!input)return 2;
 auto chip=std::make_unique<SS_SCSP>();
 for(unsigned a=0;a<sizeof(ram);a+=2)chip->GetRAMPtr()[a/2]=(unsigned(ram[a])<<8)|ram[a+1];
 // Match the observed source register programming; this intentionally starts
 // fresh envelopes, so it is a static-slot reference, not a full sound trace.
 for(unsigned a=0;a<0x1000;a+=2){uint16 value=regs[a/2];if(a<0x400&&(a%0x20)==0)value&=~0x1000;chip->RW<uint16,true>(0x100000|a,value);}
 uint16 key=regs[14*16]|0x1000;chip->RW<uint16,true>(0x100000|14*0x20,key);
 std::ofstream output(argv[2],std::ios::binary);
 for(unsigned n=0;n<44100;++n){int16 lr[2];chip->RunSample(lr);output.write(reinterpret_cast<char*>(lr),4);
  if(n%4410==0)for(unsigned i:{14u,15u}){const auto &s=chip->Slots[i];std::printf("REFERENCE_SLOT sample=%u slot=%u env=%u phase=%u addr=%u\n",n,i,s.EnvLevel,s.EnvPhase,s.CurrentAddr);}
 }
 return output?0:2;
}
