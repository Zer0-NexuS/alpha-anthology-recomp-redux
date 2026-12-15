// Original Upper Start roulette, confirmed at the original hidden-character callback.
// Failed private input branches restore the whole native snapshot. No RAM writes.
#include "../src/native_game.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <set>
int main(int argc,char**argv)try{
 if(argc!=3||sodium_init()<0)return 2;auto assets=std::make_shared<alpha::Assets>(argv[1]);if(std::string(assets->key())!="upper")throw std::runtime_error("Requires original Upper");
 const auto folder=std::filesystem::path(argv[2]);
 for(auto [base,expected]:{std::pair{2u,36u},std::pair{21u,37u}}){
  std::map<unsigned,rhk::net::Pads> script;std::ifstream input(folder/(std::to_string(base)+".txt"));std::string text;unsigned confirm=0;
  while(std::getline(input,text)){std::istringstream row(text);unsigned f;uint64_t a,b;if(row>>f>>std::hex>>a>>b){script[f]={a,b};if(!confirm&&f>=560&&(a&16)&&(b&16))confirm=f;}}
  if(!confirm)throw std::runtime_error("Missing original selection movie");
  for(auto it=script.lower_bound(confirm);it!=script.end();)it=script.erase(it);
  auto p2=[=](unsigned f)->uint64_t{return(f>=confirm&&f<confirm+3)||(f>=confirm+80&&f<confirm+83)||(f>=confirm+280&&f<confirm+283)?16:0;};
  alpha::NativeGame game(assets);rhk::net::Pads pads{};
  for(unsigned f=0;f<confirm;++f){if(auto it=script.find(f);it!=script.end())pads=it->second;game.step(pads);}
  unsigned chosen=0;std::set<unsigned> seen;
  for(unsigned field=confirm;field<confirm+800;++field){
   auto&m=game.machine();const unsigned preview=m.Read8(0xff8503);seen.insert(preview);
   {
    const auto state=game.save();
    for(unsigned k=0;k<4;++k)game.step({k?0x400u:0x410u,p2(field+k)});
    if(game.machine().Read8(0xff8503)==expected){chosen=field;break;}
    game.load(state);
   }
   game.step({0x400,p2(field)});
  }
  std::cout<<"ORIGINAL_UPPER_ROULETTE base="<<base<<" chosen_field="<<chosen<<" previews=";for(auto v:seen)std::cout<<v<<',';std::cout<<std::endl;
  if(!chosen)throw std::runtime_error("No original Start roulette confirmation selected the secret variant");
  for(unsigned f=confirm;f<=chosen+4;++f)script[f]={f==chosen?0x410u:f<chosen+4?0x400u:0u,p2(f)};
  script[chosen+80].p1=16;script[chosen+83].p1=0;script[chosen+280].p1=16;script[chosen+283].p1=0;
  for(unsigned f:{confirm,confirm+3,confirm+80,confirm+83,confirm+280,confirm+283})script[f].p2=p2(f);
  for(unsigned f=chosen+4;f<4800;++f){uint64_t p1=(f>=chosen+80&&f<chosen+83)||(f>=chosen+280&&f<chosen+283)?16:0;game.step({p1,p2(f)});}
  auto&m=game.machine();const unsigned a=m.Read8(0xff8503),b=m.Read8(0xff8903);
  std::cout<<"ORIGINAL_UPPER_SECRET base="<<base<<" selected="<<a<<","<<b<<" stage="<<m.Read16(0xff8100)/2<<" mode="<<m.Read16(0xff8000)<<","<<m.Read16(0xff8004)<<","<<m.Read16(0xff8008)<<" original_Start_roulette_confirm=1 RAM_writes=0\n";
  if(a!=expected||b!=base||m.Read16(0xff8008)!=6)throw std::runtime_error("Original secret-selection route did not reach the expected battle");
  if(m.cpu.interpreted||m.soundCpu.interpreted)throw std::runtime_error("Interpreter used");
  std::ofstream output(folder/(std::to_string(expected)+".txt"));output<<"# Original Upper: Start roulette confirmation, P1 secret/P2 base; no RAM writes\n";
  for(auto it=script.lower_bound(confirm);it!=script.end();)it=script.erase(it);
  for(unsigned f=confirm;f<4800;++f){const uint64_t a=f<chosen?0x400:f==chosen?0x410:f<chosen+4?0x400:((f>=chosen+80&&f<chosen+83)||(f>=chosen+280&&f<chosen+283))?16:0;script[f]={a,p2(f)};}
  for(auto [f,p]:script)output<<std::dec<<f<<' '<<std::hex<<p.p1<<' '<<p.p2<<'\n';
 }
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
