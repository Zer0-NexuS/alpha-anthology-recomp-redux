// Explore original player-two random-cell input timing; export cold replay movies.
// Exploratory snapshots never become the final cold acceptance result.
#include "../src/native_game.h"
#include <sodium.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
int main(int argc,char** argv)try{
 if(argc!=3||sodium_init()<0)return 2;const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
 auto assets=std::make_shared<alpha::Assets>(root/"build/runtime/alpha3");alpha::NativeGame game(assets);game.machine().drawing=false;
 std::vector<unsigned> ryu;std::ifstream nav(root/"tests/alpha3_reference_inputs/navigation.txt");std::string line;
 while(std::getline(nav,line)){std::istringstream r(line);unsigned id;r>>id;if(id)continue;std::string word;bool p1=false;while(r>>word){if(word=="P1")p1=true;else if(word=="P2")p1=false;else if(p1)ryu.push_back(std::stoul(word));}break;}
 std::vector<std::vector<unsigned>> paths;std::ifstream random(root/"tests/alpha3_reference_inputs/random-navigation.txt");
 while(std::getline(random,line)){std::istringstream r(line);unsigned player,d;r>>player;std::vector<unsigned> path;while(r>>d)path.push_back(d);if(player==1)paths.push_back(path);}
 if(paths.empty())throw std::runtime_error("Missing original player-two random cells");
 for(unsigned f=0;f<560;++f)game.step({f>=360&&f<363?0x400u:f>=430&&f<433?0x10u:0u,f>=500&&f<503?0x400u:0u});
 const auto start=game.save();std::set<unsigned> found;
 for(unsigned route=0;route<paths.size()&&found.size()<3;++route){
  game.load(start);const auto& path=paths[route];const unsigned steps=std::max(ryu.size(),path.size());
  for(unsigned step=0;step<steps;++step)for(unsigned f=0;f<40;++f)game.step({f<2&&step<ryu.size()?ryu[step]:0u,f<2&&step<path.size()?path[step]:0u});
  if(!(game.machine().Read8(0xff883e)&32))throw std::runtime_error("Original player-two route did not reach random cell");
  std::set<unsigned> previews;
  for(unsigned wait=0;wait<1800&&found.size()<3;++wait){
   const unsigned before=game.machine().Read8(0xff8903);previews.insert(before);
   if((before==21||before==30||before==31)&&!found.contains(before)){
    const auto checkpoint=game.save();for(unsigned f=0;f<64;++f)game.step({f<3||(f>=30&&f<33)?0x10u:0u,f<3||(f>=30&&f<33)?0x10u:0u});
    const unsigned chosen=game.machine().Read8(0xff8903),other=game.machine().Read8(0xff8503);
    if((chosen==21||chosen==30||chosen==31)&&other==0&&!found.contains(chosen)){
     std::map<unsigned,rhk::net::Pads> movie;movie[360].p1=0x400;movie[363]={};movie[430].p1=0x10;movie[433]={};movie[500].p2=0x400;movie[503]={};
     for(unsigned step=0;step<steps;++step){movie[560+step*40]={step<ryu.size()?ryu[step]:0u,step<path.size()?path[step]:0u};movie[562+step*40]={};}
     const unsigned confirm=560+steps*40+wait;movie[confirm]={0x10,0x10};movie[confirm+3]={};movie[confirm+30]={0x10,0x10};movie[confirm+33]={};
     std::ofstream file(out/("player2_"+std::to_string(chosen)+".txt"));file<<"# Original native random-cell choice: P1 Ryu, P2 "<<chosen<<"; no RAM writes. Cold replay required.\n";
     for(auto [f,p]:movie)file<<std::dec<<f<<' '<<std::hex<<p.p1<<' '<<p.p2<<'\n';
     found.insert(chosen);std::cout<<"ALPHA3_P2_HIDDEN_MOVIE hero="<<chosen<<" confirm="<<confirm<<" route="<<route<<" wait="<<wait<<" exploratory_state_resume=true cold_verification_pending=true RAM_writes=0\n"<<std::flush;
    }
    game.load(checkpoint);
   }
   game.step({});
  }
  std::cout<<"ALPHA3_P2_RANDOM_PREVIEWS route="<<route<<" ids=";for(auto v:previews)std::cout<<v<<',';std::cout<<std::endl;
 }
 if(found.size()!=3)throw std::runtime_error("Missing one or more original player-two hidden movies");
 if(game.machine().cpu.interpreted||game.machine().soundCpu.interpreted)throw std::runtime_error("Interpreted instructions");
 std::cout<<"ALPHA3_P2_MOVIES_EXPORTED cases=3 cold_acceptance_pending=true\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
