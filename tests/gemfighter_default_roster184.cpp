// Fresh default two-player roster replays. No snapshots, cursor/RAM writes,
// cheats, borrowed artwork or special unlock sequences.
#include "../src/native_game.h"
#include "../src/native_options/original_gemfighter.h"
#include <sodium.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>
#include <array>
static void need(bool b,const char*s){if(!b)throw std::runtime_error(s);}
static void picture(alpha::NativeGame&g,const std::filesystem::path&p){auto&m=g.machine();unsigned w=m.PictureWidth();need(w>=384&&w<=512,"Gem native picture width differs");std::ofstream f(p,std::ios::binary);f<<"P6\n"<<w<<" 224\n255\n";for(unsigned n=0;n<w*224;n++){const auto c=m.Picture()[n];const char bytes[]={char(c),char(c>>8),char(c>>16)};f.write(bytes,3);}need(bool(f),"Gem roster picture write failed");}
static std::vector<unsigned>route(unsigned start,unsigned cell){std::vector<unsigned>p;unsigned d=(cell%4+4-start)%4;if(d<=2)while(d--)p.push_back(1);else p.push_back(2);if(cell/4==1)p.push_back(4);if(cell/4==2)p.push_back(8);return p;}
int main(int argc,char**argv)try{
 if(argc!=3||sodium_init()<0)return 2;const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);auto a=std::make_shared<alpha::Assets>(root/"build/runtime/gemfighter");
 const std::array<const char*,12>names{"AKUMA","RYU","KEN","DAN","CHUN_LI","SAKURA","MORRIGAN","HSIEN_KO","FELICIA","TESSA","ZANGIEF","IBUKI"};
 for(unsigned cell=0;cell<12;cell++){
  alpha::NativeGame g(a);g.machine().drawing=false;
  for(unsigned f=0;f<700;f++){const unsigned pad=f>=360&&f<364?0x400u:f>=430&&f<434?0x10u:0u;g.step({pad,pad});}
  need(g.machine().Read16(0xff8000)==2&&g.machine().Read16(0xff8004)==2,"Gem fresh replay did not enter original player select");
  const auto p1=route(1,cell),p2=route(2,cell);
  for(unsigned move=0;move<std::max(p1.size(),p2.size());move++)for(unsigned f=0;f<40;f++)g.step({f<3&&move<p1.size()?p1[move]:0u,f<3&&move<p2.size()?p2[move]:0u});
  need(g.machine().Read8(0xff8402)==cell&&g.machine().Read8(0xff8802)==cell,"Gem natural roster route selected wrong cell");
  const auto prefix="Cell"+std::to_string(cell)+"_"+names[cell];g.machine().drawing=true;g.step({});picture(g,out/(prefix+"_Selection.ppm"));g.machine().drawing=false;
  for(unsigned f=0;f<3;f++)g.step({0x10,0x10});g.step({});
  auto fighting=[&]{auto&m=g.machine();return m.Read16(0xff8000)==2&&m.Read16(0xff8004)==4&&m.Read16(0xff8008)==4;};
  unsigned waited=0;
  while(waited<2200&&!fighting()){const unsigned pad=waited%120<3?0x10u:0u;g.step({pad,pad});waited++;}
  if(!fighting()){auto&m=g.machine();std::cerr<<"GEM_ROSTER_NO_FIGHT cell="<<cell<<" mode="<<m.Read16(0xff8000)<<","<<m.Read16(0xff8004)<<","<<m.Read16(0xff8008)<<","<<m.Read16(0xff800c)<<std::endl;return 2;}
  auto&m=g.machine();
  // Original table42ED80 selects2B5780 for submode4 (intro/health fill),
  // and2B68F0 for submode6 (active round). Recovered19F6A advances+C
  // from4to6. A health bar still filling is not gameplay-control proof.
  auto live=[&]{return fighting()&&m.Read16(0xff800c)==6&&m.Read16(0xff8440)==0x90&&m.Read16(0xff8840)==0x90&&m.Read8(0xff879f)==0&&m.Read8(0xff8b9f)==0;};
  unsigned settled=0;while((settled<600||!live())&&settled<1800){g.step({});settled++;}
  if(!live()){
   std::cerr<<"GEM_ROSTER_NOT_LIVE cell="<<cell<<" waited="<<waited<<" frame="<<m.frame<<" mode="<<m.Read16(0xff8000)<<","<<m.Read16(0xff8004)<<","<<m.Read16(0xff8008)<<","<<m.Read16(0xff800c)<<" health="<<m.Read16(0xff8440)<<","<<m.Read16(0xff8840)<<" COM="<<unsigned(m.Read8(0xff879f))<<","<<unsigned(m.Read8(0xff8b9f))<<std::endl;
   g.machine().drawing=true;g.step({});picture(g,out/(prefix+"_NotLive.ppm"));
   std::ofstream diagnostic(out/(prefix+"_NotLive.state"),std::ios::binary);auto state=g.save();diagnostic.write(reinterpret_cast<const char*>(state.data()),state.size());
   return 4;
  }
  g.machine().drawing=true;g.step({});picture(g,out/(prefix+"_Fight.ppm"));g.machine().drawing=false;
  std::ofstream headers(out/(prefix+"_ActorHeaders.bin"),std::ios::binary);for(unsigned player=0;player<2;player++)for(unsigned n=0;n<0x400;n++)headers.put(char(m.Read8(0xff8400+player*0x400+n)));need(bool(headers),"Gem actor header record failed");headers.close();
  const auto x1=int16_t(m.Read16(0xff8412)),x2=int16_t(m.Read16(0xff8812));
  for(unsigned f=0;f<12;f++)g.step({1,2});
  if((m.Read16(0xff879a)&15)!=1||(m.Read16(0xff8b9a)&15)!=2){std::cerr<<"GEM_ROSTER_INPUT cell="<<cell<<" P1="<<std::hex<<m.Read16(0xff879a)<<" P2="<<m.Read16(0xff8b9a)<<std::dec<<std::endl;return 3;}
  if(!(int16_t(m.Read16(0xff8412))>x1&&int16_t(m.Read16(0xff8812))<x2)){std::cerr<<"GEM_ROSTER_NO_MOVEMENT cell="<<cell<<" P1="<<x1<<"->"<<int16_t(m.Read16(0xff8412))<<" P2="<<x2<<"->"<<int16_t(m.Read16(0xff8812))<<std::endl;return 5;}
  need(!m.cpu.interpreted&&!m.soundCpu.interpreted,"Gem roster replay interpreted code");
  std::cout<<std::dec<<"GEM_DEFAULT_ROSTER_CHARACTER cell="<<cell<<" name="<<names[cell]<<" fresh_native_start=true players=2 ordinary_directions=true live_fight=true both_native_input_paths=true both_fighters_moved=true P1X="<<x1<<"->"<<int16_t(m.Read16(0xff8412))<<" P2X="<<x2<<"->"<<int16_t(m.Read16(0xff8812))<<" health="<<m.Read16(0xff8440)<<","<<m.Read16(0xff8840)<<" waited="<<waited<<" intro_settled="<<settled<<" interpreted=0/0"<<std::endl;
 }
 {
  alpha::NativeGame sound(a);sound.machine().drawing=false;for(unsigned f=0;f<120;f++)sound.step({});
  auto frame=[&]{sound.previewAudioFrame();sound.machine().audio.clear();};
  auto send=[&](unsigned id){std::array<uint8_t,16>p{};p[0]=id>>8;p[1]=id;p[2]=255;if(id==0xff07)p[3]=p[4]=255;unsigned wait=0;while(!sound.previewRequest(p)){need(wait++<500,"Gem native sound request timed out");frame();}for(unsigned f=0;f<4;f++)frame();};
  send(0xff07);
  for(unsigned id=0;id<alpha::native_options::gemfighterOriginalMenuSoundCount;id++){send(0xff00);send(id);if((id+1)%256==0)std::cout<<"GEM_SOUND_NATIVE_SWEEP checked="<<id+1<<std::endl;}
  send(0xff00);for(unsigned f=0;f<240;f++)frame();
  need(!sound.machine().cpu.interpreted&&!sound.machine().soundCpu.interpreted,"Gem native sound range sweep interpreted code");
  std::cout<<"GEM_NATIVE_SOUND_RANGE_SWEEP_PASS raw_IDs="<<alpha::native_options::gemfighterOriginalMenuSoundCount<<" first_0000_last_089F=true unchanged_source_driver=true interpreted=0/0 full_duration_song_playback_not_claimed=true"<<std::endl;
 }
 std::cout<<"GEM_DEFAULT_ROSTER_RUNTIME_PASS cells=12 players=2 fresh_runs=12 RAM_cursor_assists=false snapshots=false cheat_sequences=false actual_pictures_pending_visual_review=true Windows_runtime=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
