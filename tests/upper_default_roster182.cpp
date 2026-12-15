// Fresh original-controller Upper roster checks. No RAM/cursor/character writes.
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
 auto assets=std::make_shared<alpha::Assets>(root/"build/runtime/upper");need(assets->upper,"Requires original Upper");
 const std::set<unsigned> roster{0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37};
 std::ofstream log(out/"Original_Default_Roster.log");unsigned cases=0,p2Variants=0;
 for(unsigned hero:roster){if(argc==4&&hero!=unsigned(std::stoul(argv[3])))continue;
  const bool variant=hero>=36;
  for(unsigned player=0;player<(variant?2u:1u);++player){
   const auto path=root/"tests/upper_default_inputs182"/((variant?"player"+std::to_string(player+1)+"_":"")+std::to_string(hero)+".txt");
   need(std::filesystem::exists(path),"Missing current original default roster movie");
   std::ifstream file(path);need(bool(file),"Missing original Upper movie");std::map<unsigned,rhk::net::Pads> events;std::string line;
   while(std::getline(file,line)){std::istringstream row(line);unsigned f;uint64_t a,b;if(row>>f>>std::hex>>a>>b)events[f]={a,b};}need(!events.empty(),"Empty original Upper movie");
   alpha::NativeGame game(assets);need(game.upperOptions()==alpha::UpperOptions{},"Upper default settings differ");game.machine().drawing=false;rhk::net::Pads pads{};unsigned fight=0;
   const unsigned fields=std::max(2400u,events.rbegin()->first+1200u);
   for(unsigned f=0;f<fields;++f){if(auto at=events.find(f);at!=events.end())pads=at->second;game.step(pads);auto&m=game.machine();if(m.Read16(0xff8000)==2&&m.Read16(0xff8004)==4&&m.Read16(0xff8008)==6)++fight;}
   auto&m=game.machine();const unsigned a=m.Read8(0xff8503),b=m.Read8(0xff8903),base=hero==36?2:21,expectedA=variant&&player?base:hero,expectedB=variant?(player?hero:base):hero;
   std::ostringstream row;row<<"UPPER_DEFAULT_ROSTER hero="<<hero<<" variant_player="<<player+1<<" selected="<<a<<','<<b<<" fight_fields="<<fight<<" native_release="<<unsigned(m.Read8(0xff80f0))<<','<<unsigned(m.Read8(0xff80f1))<<" Arrow="<<unsigned(m.Read8(0xff4376)&1)<<" fresh_no_save=true RAM_writes=0 state_resume=false interpreted="<<m.cpu.interpreted<<'/'<<m.soundCpu.interpreted;
   log<<row.str()<<std::endl;std::cout<<row.str()<<std::endl;
   need(a==expectedA&&b==expectedB&&fight,"Fresh original Upper movie did not reach the expected matchup");need(m.Read8(0xff4376)&1,"Upper default roster lost Arrow default");need(m.Read8(0xff80f0)==4&&m.Read8(0xff80f1)==4,"Upper original default release level differs");need(!m.cpu.interpreted&&!m.soundCpu.interpreted,"Interpreted Upper roster execution");++cases;if(player)++p2Variants;
  }
 }
 if(argc==3)need(cases==37&&p2Variants==2,"Full Upper default roster coverage incomplete");
 std::cout<<"UPPER_DEFAULT_ROSTER_PASS original_fighter_entries=35 checked_cold_cases="<<cases<<" original_Start_variants_P2="<<p2Variants<<" P2_variants_complete="<<(p2Variants==2)<<" no_save=true RAM_writes=0 state_resume=false interpreted=0/0 Windows_runtime=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
