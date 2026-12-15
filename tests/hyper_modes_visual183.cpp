// Fresh original Hyper hidden-mode inputs and raw native artwork diagnostics.
// No guest-memory/program writes, saved-game resume or audio-ack substitution.
#include "../src/native_game.h"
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
 if(argc!=4||sodium_init()<0)return 2;
 const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
 auto assets=std::make_shared<alpha::Assets>(root/"build/runtime/hyper");need(assets->hyper,"Requires original Hyper assets");
 std::ifstream cases(argv[3]);need(bool(cases),"Missing source-derived version cases");
 unsigned hero,column,start,expected,knownIssue,mode,count=0;
 while(cases>>hero>>column>>start>>expected>>knownIssue>>mode){
  need(hero<36&&column<4&&start<2&&expected<128,"Invalid version case");
  need(mode==254||mode==255||(mode>=4&&mode<=7),"Invalid original hidden mode");
  const std::string label=std::to_string(hero)+"_column"+std::to_string(column)+(start?"_Start":"_normal")+"_mode"+std::to_string(mode);
  std::ifstream movie(root/"tests/hyper_reference_inputs"/(std::to_string(hero)+".txt"));need(bool(movie),"Missing own controller grid movie");
  std::map<unsigned,rhk::net::Pads> prefix;std::string line;unsigned confirm=0;
  while(std::getline(movie,line)){std::istringstream row(line);unsigned f;uint64_t a,b;if(row>>f>>std::hex>>a>>b){prefix[f]={a,b};if(!confirm&&(a&0x10)&&(b&0x10))confirm=f;}}
  need(confirm>5,"Grid movie has no two-player confirmation");
  const bool unique=assets->rom.program.at(0xab240+((hero*4+1)^1u))==255;
  std::map<unsigned,rhk::net::Pads> events;unsigned end=0;std::string firstDigest;
  for(unsigned pass=0;pass<2;pass++){
   alpha::NativeGame game(assets);need(game.hyperOptions()==alpha::HyperOptions{},"Version run did not start at defaults");game.machine().drawing=mode==255;
   rhk::net::Pads pads{},previous{};unsigned battle=0;std::array<unsigned,2> lastState{255,255},entered{};std::string lastTrace;std::array<unsigned,2> sentRefusals{},verifiedRefusals{};
   bool walkStarted=false,walkReached=false;unsigned walkReleasedAt=0;std::array<int,2> walkOrigin{},walkEnd{};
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
      }else if(mode!=255&&state==6&&sub==2){
       const unsigned visible=mode==4?3:mode==5?1:mode==6?0:2;
       if(mode==254){
        if(cursor!=2){if(f%16==0)*p[n]=4;}
        else if(sentRefusals[n]<3){if(f%16==0){*p[n]=0x401;sentRefusals[n]++;}}
        else if(f%32==0)*p[n]=0x10;
       }else if(cursor==mode){if(f>entered[n]+24&&f%32==0)*p[n]=0x10;}
       else if(cursor==visible){if(f%16==0)*p[n]=0x401;}
       else if(f%16==0)*p[n]=4;
      }else if(f%40==0&&((state>=4&&f>entered[n]+12)||(m.Read16(0xff8000)==2&&m.Read16(0xff8004)==2&&m.Read16(0xff8008)>=8)))*p[n]=0x10;
     }
    }
    if(mode==255){
     if(battle>=360&&!walkStarted){walkStarted=true;for(unsigned n=0;n<2;n++)walkOrigin[n]=int16_t(m.Read16(0xff8412+n*0x400));}
     if(!pass&&m.Read16(0xff8000)==2&&m.Read16(0xff8004)==4){pads={};if(walkStarted&&!walkReached)pads={1,2};}
    }
    if(!pass&&(f==0||pads!=previous)){events[f]=pads;previous=pads;}
    std::array<bool,2> checkRefusal{};const uint64_t actualPads[2]={pads.p1,pads.p2};
    for(unsigned n=0;n<2;n++){const unsigned b=0xff8400+n*0x400;checkRefusal[n]=mode==254&&m.Read8(b+5)==6&&m.Read8(b+4)==2&&(actualPads[n]&0x401)==0x401;}
    if(battle>=58)m.drawing=true;
    game.step(pads);
    for(unsigned n=0;n<2;n++)if(checkRefusal[n]){need(m.Read8(0xff845c+n*0x400)==2,"Original restricted EXZERO3 toggle was not refused");verifiedRefusals[n]++;}
    if(m.Read16(0xff8000)==2&&m.Read16(0xff8004)==4&&m.Read16(0xff8008)==6)battle++;
    if(mode==255&&walkStarted&&!walkReached){
     for(unsigned n=0;n<2;n++)walkEnd[n]=int16_t(m.Read16(0xff8412+n*0x400));
     if(walkEnd[0]>walkOrigin[0]+8&&walkEnd[1]<walkOrigin[1]-8){walkReached=true;walkReleasedAt=f;}
    }
    std::ostringstream state;state<<"scene="<<m.Read16(0xff8000)<<','<<m.Read16(0xff8004)<<','<<m.Read16(0xff8008);
    for(unsigned b:{0xff8400u,0xff8800u})state<<" player="<<unsigned(m.Read8(b+4))<<','<<unsigned(m.Read8(b+5))<<" cursor="<<unsigned(m.Read8(b+0x5c))<<" id="<<unsigned(m.Read8(b+0x103))<<" base="<<unsigned(m.Read8(b+0x117))<<" flags="<<unsigned(m.Read8(b+0xd3));
    if(state.str()!=lastTrace){lastTrace=state.str();trace<<"field="<<f<<' '<<lastTrace<<std::endl;}
    if(!pass&&(mode==255?(battle>=360&&walkReached&&f>=walkReleasedAt+30):battle>=60)){end=f+1;break;}
   }
   auto&m=game.machine();const unsigned a=m.Read8(0xff8503),b=m.Read8(0xff8903);const auto hash=digest(game.save());
   std::cout<<"HYPER_MODE_VISUAL case="<<label<<" pass="<<pass<<" expected="<<expected<<" selected="<<a<<','<<b<<" battle_fields="<<battle<<" final_sha256="<<hash<<" retained_source_data_issue="<<knownIssue<<std::endl;
   need(a==expected&&b==expected&&battle>=60&&!m.Read8(0xff8524)&&!m.Read8(0xff8924),"Controller-only version did not reach expected two-human battle");
   need(!m.cpu.interpreted&&!m.soundCpu.interpreted,"Interpreted Hyper version execution");
   if(mode==255){
    std::cout<<"HYPER_CONTINUOUS_ROUND case="<<label<<" pass="<<pass<<" round="<<m.Read16(0xff800c)<<" nested="<<m.Read16(0xff8010)<<" marker_DE0E="<<unsigned(m.Read8(0xffde0e))<<" sound_ram=";for(unsigned n=0;n<16;n++)std::cout<<unsigned(m.soundRam[n])<<',';std::cout<<std::endl;
    if(!pass){
     std::ofstream ram(out/(label+"_Continuous_RAM.bin"),std::ios::binary);ram.write(reinterpret_cast<const char*>(m.ram.data()),m.ram.size());
     const auto state=game.save();std::ofstream save(out/(label+"_Continuous_Game_State.bin"),std::ios::binary);save.write(reinterpret_cast<const char*>(state.data()),state.size());
     std::ofstream pic(out/(label+"_Continuous_Trace_384x224.ppm"),std::ios::binary);pic<<"P6\n384 224\n255\n";for(unsigned n=0;n<384*224;n++){const auto c=m.Picture()[n];char rgb[]={char(c),char(c>>8),char(c>>16)};pic.write(rgb,3);}
     std::ofstream inputs(out/(label+"_Continuous_Inputs.txt"));for(auto&[f,p]:events)inputs<<std::dec<<f<<' '<<std::hex<<p.p1<<' '<<p.p2<<'\n';
    }
   }
   if(mode==255){need(battle>=360&&walkReached,"Continuous original artwork diagnostic did not accept actual two-player movement");std::cout<<"HYPER_CONTINUOUS_CONTROLLER_MOVEMENT case="<<label<<" pass="<<pass<<" before="<<walkOrigin[0]<<','<<walkOrigin[1]<<" after="<<walkEnd[0]<<','<<walkEnd[1]<<" guest_RAM_assists=0 original_controller_only=true continuous_rendering_from_boot=true"<<std::endl;}
   for(unsigned base:{0xff8400u,0xff8800u}){
    std::cout<<"HYPER_MODE_FIELDS case="<<label<<" pass="<<pass<<" player_base="<<base<<" D2="<<unsigned(m.Read8(base+0xd2))<<" F1="<<unsigned(m.Read8(base+0xf1))<<" class="<<unsigned(m.Read8(base+0x122))<<" ism="<<unsigned(m.Read8(base+0x133))<<std::endl;
    if(mode==7)need((m.Read8(base+0xd2)&0x88)==0x88&&m.Read8(base+0x133)==255,"Original EXZERO3 mode bits/ISM differ");
    else if(mode==254)need(verifiedRefusals[(base-0xff8400)/0x400]==3&&m.Read8(base+0x130)==1&&(m.Read8(base+0xd2)&0x88)!=0x88,"Original special-character EXZERO3 restriction differs");
    else if(mode!=255)need(m.Read8(base+0x122)==(mode==4?2:mode==5?3:4)&&m.Read8(base+0x133)==(mode==5?255:0),"Original S-ISM class/ISM differ");
   }
   if(!pass){std::ofstream pic(out/(label+"_Raw_Native_384x224.ppm"),std::ios::binary);pic<<"P6\n384 224\n255\n";for(unsigned n=0;n<384*224;n++){const auto c=m.Picture()[n];char rgb[]={char(c),char(c>>8),char(c>>16)};pic.write(rgb,3);}need(bool(pic),"Raw native artwork capture failed");}

   if(!pass){firstDigest=hash;std::ofstream saved(out/(label+"_Inputs.txt"));for(auto&[f,p]:events)saved<<std::dec<<f<<' '<<std::hex<<p.p1<<' '<<p.p2<<'\n';}
   else need(hash==firstDigest,"Fresh recorded controller replay differs");
  }
  count++;
 }
 need(count>0,"No version cases executed");std::cout<<"HYPER_MODES_VISUAL_PASS cases="<<count<<" both_players=true fresh_defaults=true exact_fresh_controller_replay=true guest_writes=0 state_resume=false production_audio=true interpreted=0/0 rendered_artwork_NOT_verified=true Windows_runtime=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
