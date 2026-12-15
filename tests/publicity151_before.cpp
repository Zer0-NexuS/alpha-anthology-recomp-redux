// Private cold original-game scene capture; no CPU or sound state resume.
#include "../src/publicity/game_data.h"
#include "../build/publicity151/before/widescreen.h"
#include "publicity_graphics_record.h"
#include <cstdio>
int main(int argc,char**argv){try{
 if(argc<4)return 2;const bool japan=std::string_view(argv[3])=="japan";
 const int character=argc>4?std::stoi(argv[4]):-1;const unsigned fields=argc>5?std::stoul(argv[5]):6500;
 bool original=false,ko=false,noRecords=false;for(int n=6;n<argc;++n){original|=std::string_view(argv[n])=="--original";ko|=std::string_view(argv[n])=="--ko";noRecords|=std::string_view(argv[n])=="--no-records";}
 auto rom=alpha::publicity::load(argv[1],japan);cps2recomp::Machine m(rom);
 m.cpuMode=cps2recomp::M68K::Mode::Native;m.soundMode=cps2recomp::Z80::Mode::Native;m.ownPicture=false;m.Reset();m.nativeVideo.recording=true;
 alpha::publicity::Widescreen wide;const auto folder=std::filesystem::path(argv[2]);std::filesystem::create_directories(folder);
 std::ofstream trace(folder/"trace.txt");bool selected=false,won=false;
 for(unsigned f=0;f<fields;++f){
  m.players[0]=m.players[1]=0;
  if(character>=0){
   if(f>=2100&&f<2110)m.players[0]=m.players[1]=1<<10;
   if((f>=2300&&f<2310)||(f>=2500&&f<2510))m.players[0]=m.players[1]=1<<4;
   if(f>=2200&&f<2300&&m.Read16(0xff8000)==2&&m.Read16(0xff8004)==2)m.Write8(0xff84a2,character);
   if(f==2400)selected=m.Read8(0xff84a2)==character;
   if(ko&&f>=3500&&f<3530)m.Write16(0xff8840,0xffff);
   if(f>3600&&m.Read16(0xff8000)==2&&m.Read16(0xff8004)==4&&
      (m.Read16(0xff8008)>4||(m.Read16(0xff8008)==4&&m.Read16(0xff800c)>2)))won=true;
  }
  const int inputs[]={int16_t(m.Read16(0xff82a0)),m.Read16(0xff82c4),m.Read16(0xff82c6),m.Read16(0xffae00)/2};
  wide.beforeFrame(m,!original);m.RunFrame();
  uint64_t hash=14695981039346656037ull;auto add=[&](const void*p,size_t n){for(const auto*b=(const uint8_t*)p;n--;){hash=(hash^*b++)*1099511628211ull;}};
  add(m.ram.data(),m.ram.size());add(m.videoRam.data(),m.videoRam.size());add(m.audio.data(),m.audio.size()*2);
  trace<<f+1<<' '<<std::hex<<hash<<std::dec<<' '<<m.Read16(0xff8000)<<' '<<m.Read16(0xff8004)<<' '<<m.Read16(0xff8008)<<' '<<unsigned(m.Read8(0xff84a2))<<' '<<m.cpu.interpreted<<' '<<m.soundCpu.interpreted<<'\n';m.audio.clear();
  const unsigned field=f+1;
  if(!noRecords&&((character<0&&field%60==0)||(field>=2200&&field<=2300&&field%20==0)||field==3400||field==3700||field==4000||field==5000)){
   cps2recomp::NativeVideo::FrameData data;if(m.nativeVideo.LastFrame(data))alpha::publicity::review::record(folder/(std::to_string(field)+".graphics"),data,inputs);
  }
 }
 if(character>=0&&!selected)throw std::runtime_error("Private character selection did not take");
 std::printf("PUBLICITY_COLD_SCENES region=%s character=%d fields=%u selected=%d post_round=%d main_interpreted=%llu sound_interpreted=%llu\n",japan?"Japan":"USA",character,fields,selected,won,(unsigned long long)m.cpu.interpreted,(unsigned long long)m.soundCpu.interpreted);
 return 0;
}catch(const std::exception&e){std::fprintf(stderr,"%s\n",e.what());return 1;}}
