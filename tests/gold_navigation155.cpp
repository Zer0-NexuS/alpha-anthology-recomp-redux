// Private original-controller navigation inventory for reliable stage checks.
#include "../src/native_game.h"
#include <sodium.h>
#include <iostream>
#include <fstream>
#include <map>
#include <vector>
#include <deque>
#include <sstream>
static void show(alpha::NativeGame&g,unsigned f){auto&m=g.machine();std::cout<<f<<" mode="<<m.Read16(0xff8000)<<","<<m.Read16(0xff8004)<<","<<m.Read16(0xff8008)<<","<<m.Read16(0xff800c)<<" chars="<<unsigned(m.Read8(0xff8483))<<","<<unsigned(m.Read8(0xff8883))<<" computer="<<unsigned(m.Read8(0xff84a4))<<","<<unsigned(m.Read8(0xff88a4))<<'\n';}
int main(int argc,char**argv)try{
 if(argc<2)return 2;if(sodium_init()<0)return 3;auto assets=std::make_shared<alpha::Assets>(argv[1]);if(!assets->gold)throw std::runtime_error("Requires Gold");alpha::NativeGame g(assets);g.machine().drawing=false;
 for(unsigned f=0;f<560;++f){rhk::net::Pads p{};if(f>=360&&f<363)p.p1=0x400;if(f>=430&&f<433)p.p1=0x10;if(f>=500&&f<503)p.p2=0x400;g.step(p);if(f>=430&&f%10==0)show(g,f);}
 auto start=g.save();
 if(argc>3&&std::string(argv[2])=="--trace-script"){
  std::map<unsigned,rhk::net::Pads> timeline;std::ifstream file(argv[3]);if(!file)throw std::runtime_error("Missing trace script");std::string line;
  while(std::getline(file,line)){std::istringstream r(line);unsigned n,a,b;if(r>>n>>std::hex>>a>>b)timeline[n]={a,b};}
  alpha::NativeGame cold(assets);rhk::net::Pads pads{};
  for(unsigned f=0;f<1100;++f){if(auto it=timeline.find(f);it!=timeline.end())pads=it->second;cold.step(pads);if(f>=550&&f<=650)show(cold,f);}
  return 0;
 }
 if(argc>2){
  const auto folder=std::filesystem::path(argv[2]);std::filesystem::create_directories(folder);
  struct Node{std::vector<uint8_t> state;std::vector<unsigned> path;};
  std::map<unsigned,std::vector<unsigned>> paths[2];
  for(unsigned player=0;player<2;++player){
   g.load(start);g.machine().drawing=false;const uint32_t at=0xff8483+player*0x400;unsigned initial=g.machine().Read8(at);
   std::deque<Node> queue;queue.push_back({start,{}});paths[player][initial]={};
   while(!queue.empty()){
    auto node=std::move(queue.front());queue.pop_front();
    for(unsigned direction:{1u,2u,4u,8u}){
     g.load(node.state);g.machine().drawing=false;bool stable=true;unsigned candidate=0;
     for(unsigned f=0;f<40;++f){rhk::net::Pads pads{};if(f<2)(player?pads.p2:pads.p1)=direction;g.step(pads);unsigned value=g.machine().Read8(at);if(f==20)candidate=value;else if(f>20&&candidate!=value)stable=false;}
     unsigned character=g.machine().Read8(at);if(!stable)continue; // Random Select previews are not fixed character cells.
     if(character<18&&!paths[player].contains(character)){auto path=node.path;path.push_back(direction);paths[player][character]=path;queue.push_back({g.save(),std::move(path)});}
    }
   }
   if(paths[player].size()!=18)throw std::runtime_error("Original navigation did not reach all18 characters");
  }
  std::ofstream navigation(folder/"navigation.txt");
  for(unsigned character=0;character<18;++character){
   std::map<unsigned,rhk::net::Pads> timeline;timeline[360].p1=0x400;timeline[363]={};timeline[430].p1=0x10;timeline[433]={};timeline[500].p2=0x400;timeline[503]={};
   size_t length=std::max(paths[0][character].size(),paths[1][character].size());
   for(unsigned step=0;step<length;++step){rhk::net::Pads pads{};for(unsigned player=0;player<2;++player)if(step<paths[player][character].size())(player?pads.p2:pads.p1)=paths[player][character][step];timeline[560+step*40]=pads;timeline[562+step*40]={};}
   const unsigned confirm=560+length*40;timeline[confirm]={0x10,0x10};timeline[confirm+3]={};timeline[confirm+30]={0x10,0x10};timeline[confirm+33]={};
   std::ofstream script(folder/(std::to_string(character)+".txt"));script<<"# Original two-player selection, both choose character"<<character<<"; no stage RAM writes\n";
   for(auto [field,pads]:timeline)script<<std::dec<<field<<' '<<std::hex<<pads.p1<<' '<<pads.p2<<'\n';
   navigation<<character;for(unsigned player=0;player<2;++player){navigation<<" P"<<player+1;for(auto d:paths[player][character])navigation<<' '<<d;}navigation<<'\n';
  }
  std::cout<<"ORIGINAL_STAGE_NAVIGATION characters=18 players=2 cold_replay_scripts=18\n";
 }else for(unsigned dir:{1u,2u,4u,8u}){g.load(start);g.machine().drawing=false;for(unsigned f=0;f<12;++f)g.step({0,f<2?dir:0u});std::cout<<"direction="<<dir<<" ";show(g,572);}
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
