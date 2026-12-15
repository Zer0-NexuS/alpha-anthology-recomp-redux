// Exploratory original Start selection. State forks locate movies only;
// acceptance must use fresh replay with no state/RAM/cursor assistance.
#include "../src/native_game.h"
#include <sodium.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
static void need(bool b,const char*s){if(!b)throw std::runtime_error(s);}
int main(int argc,char**argv)try{
 if(argc!=3||sodium_init()<0)return 2;const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);auto assets=std::make_shared<alpha::Assets>(root/"build/runtime/upper");need(assets->upper,"Requires original Upper");
 for(auto [base,target]:{std::pair{2u,36u},std::pair{21u,37u}})for(unsigned player=0;player<2;++player){
  std::ifstream file(root/"tests/upper_default_inputs182"/(std::to_string(base)+".txt"));need(bool(file),"Missing current original base movie");std::map<unsigned,rhk::net::Pads> events;std::string line;unsigned confirm=0;
  while(std::getline(file,line)){std::istringstream row(line);unsigned f;uint64_t a,b;if(row>>f>>std::hex>>a>>b){events[f]={a,b};if(!confirm&&f>=560&&(a&16)&&(b&16))confirm=f;}}
  need(confirm,"Missing first simultaneous character confirmation");for(auto it=events.lower_bound(confirm);it!=events.end();)it=events.erase(it);
  auto padsAt=[&](unsigned f,uint64_t selected){rhk::net::Pads pads{};(player?pads.p2:pads.p1)=selected;(player?pads.p1:pads.p2)=f>=confirm&&f<confirm+3?16:0;return pads;};
  alpha::NativeGame game(assets);game.machine().drawing=false;rhk::net::Pads held{};
  for(unsigned f=0;f<confirm;++f){if(auto it=events.find(f);it!=events.end())held=it->second;game.step(held);}
  unsigned chosen=0;std::set<unsigned> seen;
  for(unsigned f=confirm;f<confirm+1000;++f){seen.insert(game.machine().Read8(0xff8503+player*0x400));const auto state=game.save();
   for(unsigned k=0;k<4;++k)game.step(padsAt(f+k,k?0x400u:0x410u));
   if(game.machine().Read8(0xff8503+player*0x400)==target){chosen=f;break;}game.load(state);game.step(padsAt(f,0x400));
  }
  std::cout<<"UPPER_VARIANT_SEARCH player="<<player+1<<" base="<<base<<" target="<<target<<" chosen="<<chosen<<" seen=";for(auto v:seen)std::cout<<v<<',';std::cout<<std::endl;need(chosen,"Original Start selection did not reach the variant");
  for(unsigned f=chosen+4;f<4800;++f){const bool confirmISM=(f>=chosen+120&&f<chosen+123)||(f>=chosen+240&&f<chosen+243);game.step(confirmISM?rhk::net::Pads{16,16}:rhk::net::Pads{});}
  const unsigned a=game.machine().Read8(0xff8503),b=game.machine().Read8(0xff8903);std::cout<<"UPPER_VARIANT_SEARCH_BATTLE player="<<player+1<<" selected="<<a<<','<<b<<" mode="<<game.machine().Read16(0xff8000)<<','<<game.machine().Read16(0xff8004)<<','<<game.machine().Read16(0xff8008)<<std::endl;
  need(a==(player?base:target)&&b==(player?target:base)&&game.machine().Read16(0xff8008)==6,"Exploratory variant confirmation did not reach battle");
  for(unsigned f=confirm;f<4800;++f){auto p=padsAt(f,f<chosen?0x400:f==chosen?0x410:f<chosen+4?0x400:0);if((f>=chosen+120&&f<chosen+123)||(f>=chosen+240&&f<chosen+243))p={16,16};events[f]=p;}
  std::ofstream movie(out/("player"+std::to_string(player+1)+"_"+std::to_string(target)+".txt"));movie<<"# Original Upper Start selection; exploratory state forks generated this movie; acceptance requires fresh replay\n";for(auto [f,p]:events)movie<<std::dec<<f<<' '<<std::hex<<p.p1<<' '<<p.p2<<'\n';need(!game.machine().cpu.interpreted&&!game.machine().soundCpu.interpreted,"Interpreted variant search");
 }
 std::cout<<"UPPER_START_VARIANTS_SEARCH_PASS sides=2 variants=2 RAM_writes=0 exploratory_state_forks=true fresh_replay_pending=true\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
