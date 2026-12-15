#include "hyper_audio_backend.h"
#include <array>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>

using Bytes=std::vector<uint8_t>;
Bytes file(const std::filesystem::path &path){
 std::ifstream stream(path,std::ios::binary);
 if(!stream)throw std::runtime_error("Missing test fixture");
 return {std::istreambuf_iterator<char>(stream),{}};
}
int main(int argc,char **argv) try{
 if(argc!=3)return 2;
 const std::filesystem::path original=argv[1];
 auto owner=[&](const std::string &name){return file(original/name);};
 alpha::hyper_backend::NativeSound sound(owner);
 alpha::hyper_backend::NativeSound restore(owner);
 const auto catalog=file(argv[2]);
 sound.loadMaxVoices(catalog);
 restore.loadMaxVoices(catalog);
 std::set<unsigned> fighters;
 unsigned checks=0;
 const auto number=[&](size_t offset,unsigned size){
  unsigned value=0;
  for(unsigned i=0;i<size;++i)value|=unsigned(catalog.at(offset+i))<<(8*i);
  return value;
 };
 for(size_t at=12;at<catalog.size();){
  const unsigned cmd=number(at,2),fighter=number(at+2,1),samples=number(at+8,4);
  fighters.insert(fighter);
  at+=12+samples*2;
  for(unsigned side=0;side<2;++side){
   sound.command([](uint32_t a){return uint8_t(a==0xbe0001?255:0);},0);
   const auto id=cmd+side*0x500;
   const auto flags=[&](uint32_t a){
    if(a==0xbe0001)return uint8_t(id>>8);
    if(a==0xbe0003)return uint8_t(id);
    if(a==0xbe000f)return uint8_t(16);
    if(a==0x19d0839+side)return uint8_t(fighter);
    return uint8_t(0);
   };
   const auto effects=sound.effect_commands;
   sound.command(flags,1);
   if(sound.active_voices()!=1||sound.effect_commands!=effects+1)throw std::runtime_error("Voice command did not play");
   Bytes snapshot;
   cps2recomp::Archive save(snapshot,true),load(snapshot,false);
   sound.serialize(save);
   restore.serialize(load);
   std::array<int16_t,24000> a{}, b{};
   sound.mix(a.data(),a.size()/2,48000);
   restore.mix(b.data(),b.size()/2,48000);
   if(!load.Ok()||!load.AtEnd()||a!=b||!std::any_of(a.begin(),a.end(),[](auto sample){return sample!=0;}))
    throw std::runtime_error("Voice snapshot playback mismatch or silence");
   ++checks;
  }
 }
 if(fighters.size()!=4||checks!=286)throw std::runtime_error("Voice coverage incomplete");
 std::cout << checks << " non-silent voice routes and equal saved PCM across both sides\n";
} catch(const std::exception &problem){
 std::cerr<<problem.what()<<'\n';
 return 1;
}
