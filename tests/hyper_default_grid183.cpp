// Fresh original Hyper grid movies with the production audio device.
// This proves the33fixed entries only; hidden Start variants need own evidence.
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
 if((argc!=3&&argc!=4)||sodium_init()<0)return 2;const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
 auto assets=std::make_shared<alpha::Assets>(root/"build/runtime/hyper");need(assets->hyper,"Requires own Hyper data");
 const std::set<unsigned> entries{0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35};unsigned cases=0;
 std::ofstream trace(out/"Default_Grid.log");
 for(unsigned hero:entries){if(argc==4&&hero!=unsigned(std::stoul(argv[3])))continue;
  std::ifstream file(root/"tests/hyper_reference_inputs"/(std::to_string(hero)+".txt"));need(bool(file),"Missing original Hyper movie");std::map<unsigned,rhk::net::Pads> events;std::string line;
  while(std::getline(file,line)){std::istringstream r(line);unsigned f;uint64_t a,b;if(r>>f>>std::hex>>a>>b)events[f]={a,b};}need(!events.empty(),"Empty original Hyper movie");
  alpha::NativeGame game(assets);need(game.hyperOptions()==alpha::HyperOptions{},"Hyper fresh defaults differ");game.machine().drawing=false;rhk::net::Pads pads{};unsigned fighting=0;
  std::string previousSelection;
  const unsigned fields=std::max(2400u,events.rbegin()->first+1200u);
  for(unsigned f=0;f<fields;f++){if(auto e=events.find(f);e!=events.end())pads=e->second;game.step(pads);auto&m=game.machine();if(m.Read16(0xff8000)==2&&m.Read16(0xff8004)==4&&m.Read16(0xff8008)==6)fighting++;
   if(argc==4&&f<1300){std::ostringstream selection;selection<<"scene="<<m.Read16(0xff8000)<<','<<m.Read16(0xff8004)<<','<<m.Read16(0xff8008);
    for(unsigned base:{0xff8400u,0xff8800u})selection<<" player="<<unsigned(m.Read8(base+4))<<','<<unsigned(m.Read8(base+5))<<" cursor="<<unsigned(m.Read8(base+0x5c))<<" id="<<unsigned(m.Read8(base+0x103))<<" base="<<unsigned(m.Read8(base+0x117))<<" flags="<<unsigned(m.Read8(base+0xd3));
    if(selection.str()!=previousSelection){previousSelection=selection.str();trace<<"HYPER_SELECTION field="<<f<<' '<<previousSelection<<std::endl;}}
  }
  auto&m=game.machine();const unsigned a=m.Read8(0xff8503),b=m.Read8(0xff8903);
  std::ostringstream row;row<<"HYPER_DEFAULT_GRID hero="<<hero<<" selected="<<a<<','<<b<<" versions="<<unsigned(m.Read8(0xff8517))<<','<<unsigned(m.Read8(0xff8917))<<" fight_fields="<<fighting<<" observed_release="<<unsigned(m.Read8(0xff80f0))<<','<<unsigned(m.Read8(0xff80f1))<<" fresh_no_save=true game_RAM_writes=0 state_resume=false audio_ack_substitution=false interpreted="<<m.cpu.interpreted<<'/'<<m.soundCpu.interpreted;
  trace<<row.str()<<std::endl;std::cout<<row.str()<<std::endl;
  need(a==hero&&b==hero&&fighting&&!m.Read8(0xff8524)&&!m.Read8(0xff8924),"Fresh original Hyper movie did not reach expected human matchup");need(!m.cpu.interpreted&&!m.soundCpu.interpreted,"Interpreted Hyper execution");cases++;
 }
 need(cases&&(argc==4||cases==33),"Incomplete Hyper fixed grid");
 std::cout<<"HYPER_DEFAULT_GRID_PASS cases="<<cases<<" both_players=true fresh_no_save=true game_RAM_writes=0 state_resume=false production_audio=true hidden_Start_variants_NOT_covered=true Windows_runtime=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
