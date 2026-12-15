#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>

// Runtime display requests are consumed by SDL; headless tests share this state.
int UpperVsync=1,UpperBilinear=0,UpperVideoStatus=0;
struct UpperOptions {
 bool coin_op=false,free_play=false;unsigned coins_per_credit=1;
 static constexpr unsigned NvramSize=0x3000;
 static constexpr unsigned NvramAddress=0x19d1000;

 void read(){
  if(std::getenv("UPPER_NO_SETTINGS"))return;
  std::ifstream in("config/hsfan-debug.cfg");int v,b,c,f,n;
  if(in>>v>>b>>c>>f>>n){UpperVsync=!!v;UpperBilinear=!!b;free_play=!!f;coins_per_credit=std::max(1,std::min(9,n));}
  coin_op=false;
 }
 bool save()const{
  if(std::getenv("UPPER_NO_SETTINGS"))return true;
  std::error_code ec;std::filesystem::create_directories("config",ec);
  if(ec)return false;
  std::ofstream out("config/hsfan-debug.cfg",std::ios::trunc);
  out<<UpperVsync<<' '<<UpperBilinear<<" 0 "<<free_play<<' '<<coins_per_credit<<'\n';
  out.close();return out.good();
 }
 static uint32_t hash(const std::array<uint8_t,NvramSize>& data){
  uint32_t h=2166136261u;for(uint8_t byte:data)h=(h^byte)*16777619u;return h;
 }
 static void put32(uint8_t* at,uint32_t v){for(unsigned i=0;i<4;++i)at[i]=uint8_t(v>>(i*8));}
 static uint32_t get32(const uint8_t* at){uint32_t v=0;for(unsigned i=0;i<4;++i)v|=uint32_t(at[i])<<(i*8);return v;}
 bool load_nvram(std::array<uint8_t,NvramSize>& data)const{
  if(std::getenv("UPPER_NO_SETTINGS"))return false;
  std::ifstream in("config/games/hsfan.nvram",std::ios::binary);
  uint8_t header[16]{};
  if(!in.read(reinterpret_cast<char*>(header),sizeof(header)))return false;
  if(std::memcmp(header,"HSFANV01",8)||get32(header+8)!=NvramSize)return false;
  std::array<uint8_t,NvramSize> candidate{};
  if(!in.read(reinterpret_cast<char*>(candidate.data()),candidate.size())||in.peek()!=std::char_traits<char>::eof()||hash(candidate)!=get32(header+12))return false;
  data=candidate;return true;
 }
 bool save_nvram(const std::array<uint8_t,NvramSize>& data)const{
  if(std::getenv("UPPER_NO_SETTINGS"))return true;
  namespace fs=std::filesystem;
  std::error_code ec;fs::create_directories("config/games",ec);if(ec)return false;
  const fs::path target="config/games/hsfan.nvram",temp="config/games/hsfan.nvram.tmp",backup="config/games/hsfan.nvram.bak";
  uint8_t header[16]{};std::memcpy(header,"HSFANV01",8);put32(header+8,NvramSize);put32(header+12,hash(data));
  {std::ofstream out(temp,std::ios::binary|std::ios::trunc);
   out.write(reinterpret_cast<const char*>(header),sizeof(header));
   out.write(reinterpret_cast<const char*>(data.data()),data.size());out.close();if(!out.good())return false;}
  if(fs::exists(target,ec)){
   fs::remove(backup,ec);ec.clear();fs::rename(target,backup,ec);if(ec)return false;
  }
  fs::rename(temp,target,ec);
  if(ec){std::error_code restore;if(fs::exists(backup,restore))fs::rename(backup,target,restore);return false;}
  return true;
 }
};
static UpperOptions upper_options;
