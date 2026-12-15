// Fresh controller discovery and exact fresh replay of original Hyper versions.
// No guest-memory/program writes, saved-game resume or audio-ack substitution.
#include "../src/native_game.h"
#include "../src/hyper_max_identity.h"
#include <sodium.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <tuple>
static void need(bool b,const char*s){if(!b)throw std::runtime_error(s);}
static std::string digest(const rhk::net::Bytes& bytes){unsigned char h[32];crypto_hash_sha256(h,bytes.data(),bytes.size());char hex[65];sodium_bin2hex(hex,sizeof(hex),h,sizeof(h));return hex;}
int main(int argc,char**argv)try{
 const bool stageRoutes=argc==5&&std::string_view(argv[4])=="--stage-routes";
 if((argc!=4&&!stageRoutes)||sodium_init()<0)return 2;
 const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
 auto assets=std::make_shared<alpha::Assets>(root/"build/runtime/hyper");need(assets->hyper,"Requires original Hyper assets");
 std::ifstream cases(argv[3]);need(bool(cases),"Missing source-derived version cases");
 unsigned hero,column,start,expected,knownIssue,count=0;
 while(cases>>hero>>column>>start>>expected>>knownIssue){
  need(hero<36&&column<4&&start<2&&expected<128,"Invalid version case");
  const std::string label=std::to_string(hero)+"_column"+std::to_string(column)+(start?"_Start":"_normal");
  std::ifstream movie(root/"tests/hyper_reference_inputs"/(std::to_string(hero)+".txt"));need(bool(movie),"Missing own controller grid movie");
  std::map<unsigned,rhk::net::Pads> prefix;std::string line;unsigned confirm=0;
  while(std::getline(movie,line)){std::istringstream row(line);unsigned f;uint64_t a,b;if(row>>f>>std::hex>>a>>b){prefix[f]={a,b};if(!confirm&&(a&0x10)&&(b&0x10))confirm=f;}}
  need(confirm>5,"Grid movie has no two-player confirmation");
  const auto& versionBytes = assets->hyperMax ? assets->external.program : assets->rom.program;
  const unsigned versionOffset = assets->hyperMax ? alpha::hyperMaxVersions - assets->externalBase() : 0xab240u;
  const bool unique=versionBytes.at(versionOffset+((hero*4+1)^1u))==255;
  std::map<unsigned,rhk::net::Pads> events;unsigned end=0;std::string firstDigest;
  for(unsigned pass=0;pass<2;pass++){
   alpha::NativeGame game(assets);need(game.hyperOptions()==alpha::HyperOptions{},"Version run did not start at defaults");game.machine().drawing=false;
   rhk::net::Pads pads{},previous{};unsigned battle=0;std::array<unsigned,2> lastState{255,255},entered{},confirmed{255,255};std::string lastTrace;
   std::ofstream trace(out/(label+(pass?"_Replay.log":"_Discovery.log")));
   const unsigned limit=pass?end:3200;
   for(unsigned f=0;f<limit;f++){
    auto&m=game.machine();
    if(pass){if(auto e=events.find(f);e!=events.end())pads=e->second;}
    else if(f<=confirm+3){
     if(auto e=prefix.find(f);e!=prefix.end())pads=e->second;
     if(unique&&start&&f>=confirm-5&&f<=confirm+3){pads.p1|=0x400;pads.p2|=0x400;}
    }else{
     pads={};uint64_t* p[2]={&pads.p1,&pads.p2};
     for(unsigned n=0;n<2;n++){
      const unsigned base=0xff8400+n*0x400,state=m.Read8(base+5),sub=m.Read8(base+4),cursor=m.Read8(base+0x5c);
      if(lastState[n]!=state){lastState[n]=state;entered[n]=f;}
      if(state==2&&sub==2&&!unique){
       if(cursor!=column){if(f%16==0)*p[n]=4;}
       else{if(start)*p[n]=0x400;if(f>entered[n]+12&&f%32==0)*p[n]|=0x10;}
      }else if(f%40==0&&((state>=4&&f>entered[n]+12)||(m.Read16(0xff8000)==2&&m.Read16(0xff8004)==2&&m.Read16(0xff8008)>=8)))*p[n]=0x10;
     }
    }
    if(!pass&&(f==0||pads!=previous)){events[f]=pads;previous=pads;}
    game.step(pads);
    if(m.Read16(0xff8000)==2&&m.Read16(0xff8004)==4&&m.Read16(0xff8008)==0)
     confirmed={m.Read8(0xff8503),m.Read8(0xff8903)};
    if(m.Read16(0xff8000)==2&&m.Read16(0xff8004)==4&&m.Read16(0xff8008)==6)battle++;
    std::ostringstream state;state<<"scene="<<m.Read16(0xff8000)<<','<<m.Read16(0xff8004)<<','<<m.Read16(0xff8008);
    for(unsigned b:{0xff8400u,0xff8800u})state<<" player="<<unsigned(m.Read8(b+4))<<','<<unsigned(m.Read8(b+5))<<" cursor="<<unsigned(m.Read8(b+0x5c))<<" id="<<unsigned(m.Read8(b+0x103))<<" base="<<unsigned(m.Read8(b+0x117))<<" flags="<<unsigned(m.Read8(b+0xd3));
    if(state.str()!=lastTrace){lastTrace=state.str();trace<<"field="<<f<<' '<<lastTrace<<std::endl;}
    if(!pass&&battle>=60){end=f+1;break;}
   }
   auto&m=game.machine();const unsigned a=m.Read8(0xff8503),b=m.Read8(0xff8903);const auto hash=digest(game.save());
   std::cout<<"HYPER_VERSION case="<<label<<" pass="<<pass<<" expected="<<expected<<" selected="<<a<<','<<b<<" stage="<<m.Read16(0xff8100)/2<<" confirmed="<<confirmed[0]<<','<<confirmed[1]<<" battle_fields="<<battle<<" final_sha256="<<hash<<" retained_source_data_issue="<<knownIssue<<std::endl;
   const bool chosen=stageRoutes?confirmed==std::array{expected,expected}:a==expected&&b==expected;
   need(chosen&&battle>=60&&!m.Read8(0xff8524)&&!m.Read8(0xff8924),"Controller-only version did not reach expected two-human battle");
   need(!m.cpu.interpreted&&!m.soundCpu.interpreted,"Interpreted Hyper version execution");
   if(!pass){firstDigest=hash;std::ofstream saved(out/(label+"_Inputs.txt"));for(auto&[f,p]:events)saved<<std::dec<<f<<' '<<std::hex<<p.p1<<' '<<p.p2<<'\n';}
   else need(hash==firstDigest,"Fresh recorded controller replay differs");
  }
  count++;
 }
 need(count>0,"No version cases executed");std::cout<<"HYPER_VERSIONS_PASS cases="<<count<<" both_players=true fresh_defaults=true exact_fresh_controller_replay=true guest_writes=0 state_resume=false production_audio=true interpreted=0/0 rendered_artwork_NOT_verified=true Windows_runtime=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
