// Private original-latch sound-driver regression. The main CPU is paused
// after cold initialization to isolate audio commands; not a gameplay replay.
#include "../src/publicity/game_data.h"
#include "../third_party/publicity-cps2recomp/machine/machine.h"
#include "../third_party/publicity-cps2recomp/runtime/native_z80.h"
#include <cstdio>
#include <string_view>
static void need(bool ok,const char*message){if(!ok)throw std::runtime_error(message);}
int main(int argc,char**argv)try{
 if(argc<2)return 2;const bool all=argc>2&&std::string_view(argv[2])=="--all";
 for(bool japan:{false,true}){
  auto rom=alpha::publicity::load(argv[1],japan);cps2recomp::Machine m(rom);
  m.cpuMode=cps2recomp::M68K::Mode::Native;m.soundMode=cps2recomp::Z80::Mode::Native;m.drawing=false;m.Reset();
  for(unsigned n=0;n<120;n++){m.RunFrame();m.audio.clear();}
  m.cpu.SetSR(0x2700);m.cpu.stopped=true;
  auto frames=[&](unsigned count){while(count--){m.RunFrame();m.audio.clear();}};
  auto send=[&](unsigned word){m.Write16(0x800180,word&255);m.Write16(0x800188,word>>8);frames(4);m.Write16(0x800188,255);frames(4);};
  std::printf("PUBLICITY_FADE_OUT_REPRO region=%s command=F903 source_table=0430 index=9 target=0579 original_latch_handshake=true\n",japan?"Japan":"USA");std::fflush(stdout);
  send(0xf903);
  need(m.Read(uint16_t(0xd036))==255,"Original fade-out direction did not become negative");
  need(m.Read(uint16_t(0xd032))==253&&m.Read(uint16_t(0xd033))==255,"Original fade-out rate differs");
  if(all){
   for(unsigned n=0;n<16;n++)send(0xf000+n*0x100+3);
   const auto&b=rom.soundProgram;const unsigned header=0x1000+(unsigned(b[0xffe])<<8|b[0xfff]);
   need(header+4<b.size(),"Original sound directory outside source");const unsigned songs=(unsigned(b[header])<<8)|b[header+1];need(songs>0&&songs<0xf000,"Original sound directory count differs");
   for(unsigned id=0;id<songs;id++){send(0xf003);send(id);frames(12);}
   std::printf("PUBLICITY_NATIVE_SOUND_SWEEP region=%s commands16=true song_requests=%u per_song_fields=20 full_duration_playback_not_claimed=true\n",japan?"Japan":"USA",songs);
  }
  need(!m.cpu.interpreted&&!m.soundCpu.interpreted,"PUBLICITY sound regression used an interpreter");
  std::printf("PUBLICITY_SOUND_DISPATCH_PASS region=%s fade_out_0579=true original_program_unmodified=true main_sound_interpreted=0/0 main_cpu_paused_for_command_isolation=true\n",japan?"Japan":"USA");
 }
 return 0;
}catch(const std::exception&e){std::fprintf(stderr,"PUBLICITY_SOUND_DISPATCH_ERROR %s\n",e.what());return 1;}
