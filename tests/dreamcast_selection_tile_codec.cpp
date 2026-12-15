// Private offline asset check against the unchanged original native decoder.
#include "../src/naomi/native_memory.h"
#include "dream/runtime/sh4/ctx.h"
#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <limits>
#include <vector>
namespace dream::gen {void fn_8c0101b4(dream::sh4::Ctx&,dream::Memory&);}
int main(int n,char**a)try{
 if(n!=3)throw std::runtime_error("usage: original-boot tile-fixtures");
 std::ifstream boot(a[1],std::ios::binary),fixture(a[2],std::ios::binary);
 dream::mem::DcMemory m;alpha::naomi::memory::Scope bind(m);
 std::vector<char> code((std::istreambuf_iterator<char>(boot)),{});
 if(code.size()!=1778144)throw std::runtime_error("Original boot fixture differs");
 std::copy(code.begin(),code.end(),m.ram()+0x10000);
 unsigned checks=0,bytes=0;
 for(;;){
  std::uint32_t count=0;fixture.read(reinterpret_cast<char*>(&count),4);
  if(fixture.eof())break;
  if(!fixture||count==0||count>1024)throw std::runtime_error("Invalid tile fixture");
  std::array<unsigned char,128> expected{};std::vector<char> packed(count);
  fixture.read(reinterpret_cast<char*>(expected.data()),128);fixture.read(packed.data(),count);
  if(!fixture)throw std::runtime_error("Truncated tile fixture");
  std::copy(packed.begin(),packed.end(),m.ram()+0x600000);std::fill_n(m.ram()+0x500000,144,0x5a);
  dream::sh4::Ctx c{};c.r[4]=0x8c600000;c.r[5]=0x8c500000;c.r[15]=0x8c1ff000;
  c.pr=0x8c0000f0;c.next_event=std::numeric_limits<std::uint64_t>::max();
  dream::gen::fn_8c0101b4(c,m);
  if(c.r[5]!=0x8c500080||!std::equal(expected.begin(),expected.end(),m.ram()+0x500000)
     ||!std::all_of(m.ram()+0x500080,m.ram()+0x500090,[](auto b){return b==0x5a;}))
    throw std::runtime_error("Original native tile decoder differs at fixture "+std::to_string(checks));
  ++checks;bytes+=128;
 }
 if(m.faults().total())throw std::runtime_error("Original tile decode fault");
 std::cout<<"{\"passed\":true,\"original_native_decoder\":\"8c0101b4\",\"tiles\":"<<checks
 <<",\"decoded_bytes\":"<<bytes<<",\"out_of_bounds_writes\":0,\"runtime_decoder_added\":false}\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
