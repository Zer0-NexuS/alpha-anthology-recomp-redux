// Exploratory original-controller navigation; state forks generate movies.
// Acceptance requires fresh replay of the generated movies without state resume.
#include "../src/native_game.h"
#include <sodium.h>
#include <iostream>
#include <fstream>
#include <map>
#include <vector>
#include <deque>
#include <set>
#include <sstream>
static void show(alpha::NativeGame&g,unsigned f){auto&m=g.machine();std::cout<<f<<" mode="<<m.Read16(0xff8000)<<","<<m.Read16(0xff8004)<<","<<m.Read16(0xff8008)<<","<<m.Read16(0xff800c)<<" chars="<<unsigned(m.Read8(0xff8503))<<","<<unsigned(m.Read8(0xff8903))<<" computer="<<unsigned(m.Read8(0xff8524))<<","<<unsigned(m.Read8(0xff8924))<<'\n';}
int main(int argc,char**argv)try{
 if(argc<2)return 2;if(sodium_init()<0)return 3;auto assets=std::make_shared<alpha::Assets>(argv[1]);if(std::string(assets->key())!="upper")throw std::runtime_error("Requires original Upper");alpha::NativeGame g(assets);g.machine().drawing=false;
 for(unsigned f=0;f<560;++f){rhk::net::Pads p{};if(f>=360&&f<363)p.p1=0x400;if(f>=430&&f<433)p.p1=0x10;if(f>=500&&f<503)p.p2=0x400;g.step(p);if(f>=430&&f%10==0)show(g,f);}
 {
  const auto&m=g.machine();std::ofstream ppm("build/upper-145-selection-root.ppm",std::ios::binary);ppm<<"P6\n384 224\n255\n";
  for(unsigned n=0;n<384*224;++n){auto c=m.Picture()[n];char b[]={char(c),char(c>>8),char(c>>16)};ppm.write(b,3);}
 }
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
  std::vector<std::vector<unsigned>> randomPaths[2];
  for(unsigned player=0;player<2;++player){
   g.load(start);const uint32_t at=0xff8503+player*0x400;unsigned initial=g.machine().Read8(at);
   auto cell=[&](){auto&m=g.machine();uint64_t key=0;for(unsigned i=0;i<4;++i)key=(key<<16)|m.Read16(0xff8400+player*0x400+0x10+i*2);return key;};
   std::set<uint64_t> cells{cell()};std::deque<Node> queue;queue.push_back({start,{}});paths[player][initial]={};
   while(!queue.empty()){
    auto node=std::move(queue.front());queue.pop_front();
    for(unsigned direction:{1u,2u,4u,8u}){
     g.load(node.state);bool stable=true;unsigned candidate=0;
     for(unsigned f=0;f<40;++f){rhk::net::Pads pads{};if(f<2)(player?pads.p2:pads.p1)=direction;g.step(pads);unsigned value=g.machine().Read8(at);if(f==20)candidate=value;else if(f>20&&candidate!=value)stable=false;}
     unsigned character=g.machine().Read8(at);auto path=node.path;path.push_back(direction);
     const auto key=cell();const auto random=g.machine().Read8(0xff8400+player*0x400+0x3e);
     if(cells.insert(key).second){
      if(cells.size()>64)throw std::runtime_error("Selection cursor did not identify a bounded native grid");
      if(random){randomPaths[player].push_back(path);std::cout<<"RANDOM_CELL player="<<player+1<<" key="<<key<<" flag="<<unsigned(random)<<" path=";for(auto d:path)std::cout<<d<<',';std::cout<<std::endl;}
      queue.push_back({g.save(),path});
     }
     if(stable&&!random&&character<64&&!paths[player].contains(character))paths[player][character]=path;
    }
   }
   std::cout<<"STABLE_PLAYER "<<player+1<<" cells="<<paths[player].size()<<" ids=";for(auto&[id,path]:paths[player])std::cout<<id<<',';std::cout<<std::endl;
   if(paths[player].size()<25)throw std::runtime_error("Original navigation did not reach the25 original grid characters");
  }
  std::ofstream randomNavigation(folder/"random-navigation.txt");
  for(unsigned player=0;player<2;++player)for(const auto&path:randomPaths[player]){randomNavigation<<player;for(auto d:path)randomNavigation<<' '<<d;randomNavigation<<'\n';}
  std::ofstream navigation(folder/"navigation.txt");
  for(const auto &[character,route]:paths[0]){
   if(!paths[1].contains(character))throw std::runtime_error("Player selections differ");
   std::map<unsigned,rhk::net::Pads> timeline;timeline[360].p1=0x400;timeline[363]={};timeline[430].p1=0x10;timeline[433]={};timeline[500].p2=0x400;timeline[503]={};
   size_t length=std::max(paths[0][character].size(),paths[1][character].size());
   for(unsigned step=0;step<length;++step){rhk::net::Pads pads{};for(unsigned player=0;player<2;++player)if(step<paths[player][character].size())(player?pads.p2:pads.p1)=paths[player][character][step];timeline[560+step*40]=pads;timeline[562+step*40]={};}
   const unsigned confirm=560+length*40;timeline[confirm]={0x10,0x10};timeline[confirm+3]={};timeline[confirm+120]={0x10,0x10};timeline[confirm+123]={};timeline[confirm+240]={0x10,0x10};timeline[confirm+243]={};
   std::ofstream script(folder/(std::to_string(character)+".txt"));script<<"# Original two-player selection, both choose character"<<character<<"; no stage RAM writes\n";
   for(auto [field,pads]:timeline)script<<std::dec<<field<<' '<<std::hex<<pads.p1<<' '<<pads.p2<<'\n';
   navigation<<character;for(unsigned player=0;player<2;++player){navigation<<" P"<<player+1;for(auto d:paths[player][character])navigation<<' '<<d;}navigation<<'\n';
  }
  std::cout<<"ORIGINAL_STAGE_NAVIGATION characters="<<paths[0].size()<<" players=2 cold_replay_scripts="<<paths[0].size()<<"\n";
 }else for(unsigned dir:{1u,2u,4u,8u}){g.load(start);for(unsigned f=0;f<12;++f)g.step({0,f<2?dir:0u});std::cout<<"direction="<<dir<<" ";show(g,572);}
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
