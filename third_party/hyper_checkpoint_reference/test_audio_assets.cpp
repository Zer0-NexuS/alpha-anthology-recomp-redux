#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <fstream>
#include <filesystem>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <cassert>
struct NativeBoard{using Loader=std::function<std::vector<uint8_t>(const std::string&)>;};
struct NativeGame{struct Memory{std::vector<uint8_t> ram;}memory;unsigned frame=0;};
template<class T>T readmem(NativeGame::Memory* m,uint32_t a){T v;std::memcpy(&v,m->ram.data()+a,sizeof(T));return v;}
template<class T>void writemem(NativeGame::Memory* m,uint32_t a,T v){std::memcpy(m->ram.data()+a,&v,sizeof(T));}
#include "native_audio.hpp"
struct NativeSoundTest{
 static void run(NativeBoard::Loader load){
  NativeGame g;g.memory.ram=load("initial.bin");NativeSound sound(load);std::vector<int16_t> pcm(1610);unsigned nonzero=0;
  auto command=[&](unsigned c){auto& b=g.memory.ram;b[0xbe001f]=0;b[0xbe0001]=c>>8;b[0xbe0003]=c;b[0xbe0007]=0;b[0xbe0009]=0;b[0xbe000f]=16;sound.tick(g);};
  for(unsigned c=0;c<0x1200;++c){try{sound.stop(-1);command(c);sound.mix(pcm.data(),805,48000);++g.frame;nonzero+=std::any_of(pcm.begin(),pcm.end(),[](int16_t n){return n!=0;});}catch(const std::exception& e){fprintf(stderr,"command %04x: %s\n",c,e.what());throw;}}
  std::printf("ALL_CUES commands=%u music=%u effects=%u announcers=%u unmapped=%u nonzero_first_frames=%u\n",sound.commands,sound.music_commands,sound.effect_commands,sound.announcer_commands,sound.unmapped,nonzero);
  // Independent decoder output plus exact loop-history checks for music used in-game.
  for(unsigned id:{2u,56u,1u}){
   char name[32];std::snprintf(name,sizeof(name),"Y_%04u.adx",id);auto bytes=load(name);auto w=NativeSound::adx(bytes);auto reference=NativeSound::decode_adx(bytes);NativeSound::Stream s;uint64_t count=0;
   std::ofstream f(std::string("hyper_project/build/")+name+".s16le",std::ios::binary);f.write((char*)reference.data(),reference.size()*2);
   for(unsigned loop=0;loop<3;++loop){if(loop&&!w->loop)break;for(unsigned i=loop?w->loop_start:0;i<w->loop_end;++i){auto* p=NativeSound::streamed(*w,s,i);for(unsigned c=0;c<w->channels;++c){assert(p[c]==reference[i*w->channels+c]);++count;}}}
   std::printf("ADX_LOOP id=%u samples_checked=%llu loop=%u\n",id,(unsigned long long)count,w->loop);
  }
  sound.stop(-1);command(2);sound.mix(pcm.data(),805,48000);assert(sound.active_voices());command(0xff05);sound.mix(pcm.data(),805,48000);assert(!sound.active_voices());assert(std::all_of(pcm.begin(),pcm.end(),[](int16_t n){return !n;}));
  command(0xe0);for(unsigned i=0;i<300;++i)sound.mix(pcm.data(),805,48000);assert(!sound.looping_effects());
  std::printf("PASS stop silence, finite stereo cue, all cue assets and loop histories\n");
 }
};
int main(){try{NativeSoundTest::run([](const std::string& n){for(auto root:{"hyper_project/build/hyper_banks","anthology/all_x","hyper_project/build/hyper_audio"}){auto p=std::filesystem::path(root)/n;if(std::filesystem::exists(p)){std::ifstream f(p,std::ios::binary);return std::vector<uint8_t>(std::istreambuf_iterator<char>(f),{});}}throw std::runtime_error("missing_"+n);});}catch(const std::exception&e){fprintf(stderr,"FAIL %s\n",e.what());return 1;}}
