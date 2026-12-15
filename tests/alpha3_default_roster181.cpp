// Fresh original-controller roster coverage; no RAM/character/cursor writes.
#include "../src/native_game.h"
#include <sodium.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
static void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
int main(int argc,char** argv)try{
 if(argc!=3||sodium_init()<0)return 2;const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
 auto assets=std::make_shared<alpha::Assets>(root/"build/runtime/alpha3");need(assets->isAlpha3(),"Requires original Alpha3");
 const std::set<unsigned> roster{0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,21,22,24,25,26,27,28,29,30,31};
 std::ofstream report(out/"Original_Default_Roster.log");unsigned total=0;
 for(unsigned hero:roster){
  std::ifstream file(root/"tests/alpha3_reference_inputs"/(std::to_string(hero)+".txt"));need(bool(file),"Missing original roster script");
  std::map<unsigned,rhk::net::Pads> events;std::string line;while(std::getline(file,line)){std::istringstream row(line);unsigned f;uint64_t a,b;if(row>>f>>std::hex>>a>>b)events[f]={a,b};}
  const bool hidden=hero==21||hero==30||hero==31;
  for(unsigned swap=0;swap<(hidden?2u:1u);++swap){
   if(swap){
    events.clear();std::ifstream p2(root/"tests/alpha3_default_inputs181"/("player2_"+std::to_string(hero)+".txt"));need(bool(p2),"Missing original player-two hidden movie");
    while(std::getline(p2,line)){std::istringstream row(line);unsigned f;uint64_t a,b;if(row>>f>>std::hex>>a>>b)events[f]={a,b};}
   }
   alpha::NativeGame game(assets);game.machine().drawing=false;rhk::net::Pads pads{};unsigned fight=0;
   const unsigned fields=std::max(2400u,events.rbegin()->first+1200u);
   for(unsigned f=0;f<fields;++f){if(auto at=events.find(f);at!=events.end())pads=at->second;game.step(pads);
    auto&m=game.machine();if(m.Read16(0xff8000)==2&&m.Read16(0xff8004)==4&&m.Read16(0xff8008)==6)++fight;
   }
   auto&m=game.machine();const unsigned a=m.Read8(0xff8503),b=m.Read8(0xff8903),expectedA=swap?0:hero,expectedB=hidden?(swap?hero:0):hero;
   std::ostringstream result;result<<"ALPHA3_DEFAULT_ROSTER hero="<<hero<<" swap="<<swap<<" selected="<<a<<','<<b<<" release="<<unsigned(m.Read8(0xff80f0))<<','<<unsigned(m.Read8(0xff80f1))<<" fight_fields="<<fight<<" fresh_no_save=true RAM_writes=0 interpreted="<<m.cpu.interpreted<<'/'<<m.soundCpu.interpreted;
   report<<result.str()<<std::endl;std::cout<<result.str()<<std::endl;
   need(a==expectedA&&b==expectedB&&fight,"Fresh original roster input selected the wrong fighter or did not reach battle");
   need(m.Read8(0xff80f0)==4&&m.Read8(0xff80f1)==4,"Original default release level differs");
   need(!m.cpu.interpreted&&!m.soundCpu.interpreted,"Original roster used interpreted instructions");++total;
  }
 }
 std::cout<<"ALPHA3_DEFAULT_ROSTER_PASS fighters=28 cold_cases="<<total<<" both_players=true original_release_level=4 settings_default=true save_required=false RAM_writes=0 state_resume=false interpreted=0/0\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
