// Original-format Gen control trace. A private dispatch observer delegates
// unchanged native routines and reads RAM without charging guest bus clocks.
#include "../src/native_game.h"
#include "../third_party/cps2recomp/runtime/native.h"
#include <sodium.h>
#include "zero2alpha_mash_candidate.h"
#include <algorithm>
#include <fstream>
#include <map>
#include <sstream>
#include <iostream>
static const cps2recomp::NativeCode* originalCode;
static unsigned field;
static bool repair=false;
static uint16_t word(cps2recomp::M68K&c,unsigned at){return unsigned(c.ram[at&65535])<<8|c.ram[(at+1)&65535];}
static void observe(cps2recomp::M68K&c){
 const unsigned pc=c.pc;
 auto e=std::lower_bound(originalCode->entries,originalCode->entries+originalCode->entryCount,pc,[](auto&entry,unsigned address){return entry.address<address;});
 if(e==originalCode->entries+originalCode->entryCount||e->address!=pc)throw std::runtime_error("Trace dispatch lookup failed");
 const bool log=field>=1399&&field<=1499&&(c.a[6]==0xff8400||c.a[6]==0xff8800)&&((pc>=0x50b78&&pc<0x50d20)||(pc>=0x3b2b4&&pc<=0x3b3cc));
 if(log)std::cout<<std::dec<<field<<" ENTRY "<<std::hex<<pc<<" actor="<<c.a[6]<<" state="<<word(c,c.a[6]+4)<<","<<word(c,c.a[6]+6)<<" control="<<word(c,c.a[6]+0x108)<<","<<word(c,c.a[6]+0x10a)<<" new_release="<<word(c,c.a[6]+0x10c)<<","<<word(c,c.a[6]+0x10e)<<" timer3a="<<unsigned(c.ram[(c.a[6]+0x3a)&65535])<<" duration32="<<word(c,c.a[6]+0x32)<<" frameptr="<<word(c,c.a[6]+0x1c)<<","<<word(c,c.a[6]+0x1e)<<" animflags="<<word(c,c.a[6]+0x34)<<" counters="<<word(c,c.a[6]+0x1b0)<<","<<word(c,c.a[6]+0x1b2)<<","<<word(c,c.a[6]+0x1b8)<<","<<word(c,c.a[6]+0x1ba)<<" sr="<<c.SR()<<'\n';
 const unsigned actor=c.a[6];const auto old4=word(c,actor+4),old6=word(c,actor+6);
 if(repair&&e->fn==zero2alpha_fn_03FA16)private_gen_mash(c);else e->fn(c);
 if(field>=1399&&(actor==0xff8400||actor==0xff8800)&&(old4!=word(c,actor+4)||old6!=word(c,actor+6)))std::cout<<std::dec<<field<<" STATE_CHANGE actor="<<std::hex<<actor<<" pc="<<pc<<" next="<<c.pc<<" old="<<old4<<","<<old6<<" new="<<word(c,actor+4)<<","<<word(c,actor+6)<<" new_release="<<word(c,actor+0x10c)<<","<<word(c,actor+0x10e)<<" timer3a="<<unsigned(c.ram[(actor+0x3a)&65535])<<" counters="<<word(c,actor+0x1c8)<<","<<word(c,actor+0x1ca)<<"\n";
 if(log)std::cout<<std::dec<<field<<" EXIT "<<std::hex<<pc<<" next="<<c.pc<<" state="<<word(c,c.a[6]+4)<<","<<word(c,c.a[6]+6)<<" timer3a="<<unsigned(c.ram[(c.a[6]+0x3a)&65535])<<" sr="<<c.SR()<<'\n';
}
int main(int argc,char**argv)try{
 if((argc!=3&&argc!=4)||sodium_init()<0)return 2;auto assets=std::make_shared<alpha::Assets>(argv[1]);if(!assets->zero2alpha)throw std::runtime_error("Requires Zero2Alpha");alpha::NativeGame game(assets);auto&m=game.machine();
 std::ifstream file(argv[2]);if(!file)throw std::runtime_error("Missing original script");std::map<unsigned,rhk::net::Pads> inputs;std::string line;
 while(std::getline(file,line)){std::istringstream r(line);unsigned f,p1,p2;if(r>>f>>std::hex>>p1>>p2)inputs[f]={p1,p2};}
 repair=argc==4&&std::string(argv[3])=="--repair";originalCode=m.cpu.nativeCode;auto traceCode=*originalCode;std::vector<cps2recomp::NativeEntry> entries(originalCode->entries,originalCode->entries+originalCode->entryCount);for(auto&e:entries)e.fn=observe;traceCode.entries=entries.data();
 rhk::net::Pads pads{};
 for(field=0;field<1500;++field){if(auto i=inputs.find(field);i!=inputs.end())pads=i->second;if(field>=1400)pads={2,2};if(field==1399)m.cpu.nativeCode=&traceCode;game.step(pads);}
 if(m.cpu.interpreted||m.soundCpu.interpreted)throw std::runtime_error("Interpreter used");std::cout<<"GEN_ORIGINAL_NATIVE_TRACE interpreted=0/0 fields=1500 repair="<<repair<<" camera="<<m.Read16(0xff82a2)<<" x="<<m.Read16(0xff8412)<<","<<m.Read16(0xff8812)<<"\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
