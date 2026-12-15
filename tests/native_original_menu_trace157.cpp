// Private original OPTION task service trace. Never linked into a player.
#include "../cache/aot/native_options_gold/original_menu.h"
#include <fstream>
#include <iostream>
#include <vector>
#include <cstring>
using alpha::native_options::Context;
int main(int argc,char**argv)try{
 if(argc!=3)return 2;
 std::vector<uint8_t>memory(32*1024*1024),scratch(0x4000);
 auto file=[](const char*p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Source data missing");return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)),{});};
 auto module=file(argv[1]),elf=file(argv[2]);
 std::copy(module.begin(),module.end(),memory.begin()+0x1f0000);
 std::copy(elf.begin()+512,elf.end(),memory.begin()+0x100000);
 auto ptr=[&](uint32_t a,unsigned n)->uint8_t*{
  if(a<memory.size()&&n<=memory.size()-a)return memory.data()+a;
  if(a>=0x70000000&&a-0x70000000+n<=scratch.size())return scratch.data()+a-0x70000000;
  throw std::runtime_error("Original data address unmapped: "+std::to_string(a));
 };
 Context c;c.read=[&](uint32_t a,unsigned n){uint64_t v=0;auto p=ptr(a,n);for(unsigned i=0;i<n;++i)v|=uint64_t(p[i])<<(8*i);return v;};
 c.write=[&](uint32_t a,uint64_t v,unsigned n){auto p=ptr(a,n);for(unsigned i=0;i<n;++i)p[i]=v>>(8*i);};
 c.put(29,0x1f00000);c.put(31,0);c.pc=0x4b4330;
 c.store(0x19e430,0x19d4000,4);c.store(0x19e438,0x19d1000,4);c.store(0x19e440,0x19d8000,4);c.store(0x19e448,0x19d9000,4);
 unsigned frames=0;
 for(unsigned i=0;i<2000000;++i){
  if(alpha::native_options::gold::dispatch(c))continue;
  std::cout<<std::hex<<"IMPORT "<<c.pc<<" from "<<c.get(31)-8<<" args";
  for(unsigned r=4;r<10;++r)std::cout<<' '<<c.get(r);
  std::cout<<" state "<<c.load(0x7835a0,8)<<'\n';
  if(c.pc==0x118a60){std::memmove(ptr(c.get(4),c.get(6)),ptr(c.get(5),c.get(6)),c.get(6));c.put(2,c.get(4));c.pc=c.get(31);continue;}
  if(c.pc==0x200620&&frames++<300){c.pc=c.get(31);continue;}
  return 3;
 }
 throw std::runtime_error("Original task did not yield");
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
