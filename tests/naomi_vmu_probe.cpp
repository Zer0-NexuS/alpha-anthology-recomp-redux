// Private command/RAM probe. Zero GPU feedback is diagnostic only.
#include "session.h"
#include "vmu_policy.h"
#include <set>
#include "vmu_files.h"
#include <fstream>
#include <iostream>
#include <sodium.h>
#include <sstream>
#include "dream/runtime/sh4/abi.h"
namespace dream::sh4 {void replace_function_range(std::uint32_t,std::uint32_t,const FunctionEntry*,std::size_t);}
namespace dream::gen {void fn_8c34a5f8(dream::sh4::Ctx&,dream::Memory&);}
static void lookup_trace(dream::sh4::Ctx& c,dream::Memory& m){char name[17]{};for(unsigned i=0;i<16;++i)name[i]=char(m.read8(c.r[5]+i));std::fprintf(stderr,"NATIVE_VMU_LOOKUP caller=%08x port=%u file=%s country=%u\n",c.pc,c.r[4],name,m.read8(0x8c446a69));dream::gen::fn_8c34a5f8(c,m);}
static void dump(const std::filesystem::path&p,const void*d,std::size_t n){std::ofstream f(p,std::ios::binary);f.write(static_cast<const char*>(d),n);}
int main(int argc,char**argv)try{
 if(argc!=4)throw std::runtime_error("Usage: probe game fresh-work fields");auto image=alpha::naomi::load_game(argv[1]);std::filesystem::path out=argv[2];std::filesystem::create_directories(out);unsigned limit=std::stoul(argv[3]);auto path=out/"card.bin";if(!std::filesystem::exists(path))alpha::naomi::vmu::write(path,alpha::naomi::vmu::blank());if(std::getenv("ALPHA_TEST_PREPARE_CARD"))alpha::naomi::vmu::write(path,alpha::naomi::vmu::prepare_naomi_card(alpha::naomi::vmu::read(path),std::getenv("ALPHA_TEST_ENGLISH")?alpha::GameLanguage::English:alpha::GameLanguage::Japanese));
 auto second=out/"card2.bin";const bool dual=std::getenv("ALPHA_TEST_DUAL_VMU");if(dual&&!std::filesystem::exists(second))std::filesystem::copy_file(path,second);
 struct Input{unsigned frame,p1,p2;};std::vector<Input> inputs;if(const char* script=std::getenv("ALPHA_TEST_INPUT")){std::ifstream f(script);std::string line;while(std::getline(f,line)){std::istringstream s(line);Input v;if(s>>v.frame>>std::hex>>v.p1>>v.p2)inputs.push_back(v);}}unsigned frame=0,renders=0;alpha::naomi::HostCallbacks host;host.vmu_cards=[&]{if(std::getenv("ALPHA_TEST_HOT_INSERT")&&frame<1850)return std::array<std::filesystem::path,2>{};return std::array<std::filesystem::path,2>{path,dual?second:std::filesystem::path{}};};host.audio=[](auto){};host.stopping=[&]{return frame>=limit;};host.vblank=[&](auto f){frame=f;};host.input=[&](unsigned p){if(!inputs.empty()){unsigned value=0;for(const auto&v:inputs)if(v.frame<=frame)value=p?v.p2:v.p1;return value;}if(p)return 0u;if(std::getenv("ALPHA_TEST_OPERATOR")&&frame>=600&&frame<610)return 1u<<18;if(frame>=1000&&frame<1008)return 1u<<15;return 0u;};
 host.inspect=[&](auto f,auto ram){if(std::getenv("ALPHA_TEST_VMU_STATE")&&(f==1800||f==2299)){auto prefix=out/("vmu-state-"+std::to_string(f));dump(prefix.string()+".config",ram.data()+0x4468f0,0x2c0);dump(prefix.string()+".protocol",ram.data()+0x45d7c8,0x300);dump(prefix.string()+".flags",ram.data()+0x420190,32);std::fprintf(stderr,"VMU_STATE field=%llu country=%u mode=%u players=%u\n",(unsigned long long)f,ram[0x446a69],ram[0x4468fc],ram[0x420199]);}if(std::getenv("ALPHA_TEST_RAM")&&(f==500||f==800||f==1200||f==1600)){auto name=out/("ram-"+std::to_string(f)+".bin");dump(name,ram.data(),ram.size());}};
 const unsigned capture=std::getenv("ALPHA_TEST_CAPTURE")?std::stoul(std::getenv("ALPHA_TEST_CAPTURE")):0;
 host.render=[&](auto p){++renders;if(capture?frame==capture:(frame==1899||frame==2299||frame==2699||frame==3099||frame==3499||frame==3899)){auto name=out/("packet-"+std::to_string(frame));dump(name.string()+".commands",p.commands.data(),p.commands.size()*160);dump(name.string()+".vram",p.videoData(),p.videoBytes());dump(name.string()+".regs",p.registers.data(),p.registers.size()*4);dump(name.string()+".tiles",p.tiles.data(),p.tiles.size()*4);std::cout<<"CAPTURE frame="<<frame<<" renders="<<renders<<'\n'<<std::flush;}unsigned fmt=unsigned(p.destination.format),bpp=fmt==2?3:fmt==3?4:2;return std::vector<std::uint32_t>((p.width*p.height*bpp+3)/4);};
 host.language=std::getenv("ALPHA_TEST_ENGLISH")?alpha::naomi::Language::English:alpha::naomi::Language::Japanese;
 if(std::getenv("ALPHA_TEST_TRACE_VMU")){static const dream::sh4::FunctionEntry entry{0x8c34a5f8,lookup_trace};dream::sh4::replace_function_range(0x8c34a5f8,0x8c34a5fa,&entry,1);}
 if(std::getenv("ALPHA_TEST_VMU_STATE"))alpha::naomi::selector_country_trace=+[](std::uint32_t pc,unsigned actual,unsigned selected){static std::set<std::uint32_t> seen;if(seen.insert(pc).second)std::fprintf(stderr,"SELECTOR_COUNTRY pc=%08x original=%u selected=%u\n",pc,actual,selected);};
 alpha::naomi::run_game(image,out/"naomi.save",host);std::cout<<"PROBE fields="<<frame<<" renders="<<renders<<'\n';
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
