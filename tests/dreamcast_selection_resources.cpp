#include "../src/dreamcast/language_resources.h"
#include "../src/naomi/native_memory.h"
#include <algorithm>
#include <fstream>
#include <iostream>
static unsigned checks=0;
static void check(bool v){++checks;if(!v)throw std::runtime_error("Selection resource regression failed");}
static std::vector<unsigned char> read(const char*p){std::ifstream f(p,std::ios::binary);return {(std::istreambuf_iterator<char>(f)),{}};}
int main(int argc,char**argv)try{
 if(argc!=3)throw std::runtime_error("usage: original-selection english-selection");
 auto before=read(argv[1]),after=read(argv[2]);check(before.size()==1146880&&after.size()==before.size());
 dream::mem::DcMemory memory;alpha::naomi::memory::Scope binding(memory);constexpr unsigned base=0x0c300000,lba=545671,sectors=560;
 auto* staging=memory.ram()+base-0x0c000000;
 {
  alpha::dreamcast::LocalizationScope english(alpha::GameLanguage::English,memory);
  for(unsigned step:{1,7,64,127,560}){
   std::fill_n(staging-16,before.size()+32,0x5a);
   for(unsigned first=0;first<sectors;first+=step){auto n=std::min(step,sectors-first);std::copy_n(before.data()+first*2048,n*2048,staging+first*2048);alpha::dreamcast::localize_resource_read(lba+first,n,base+first*2048,memory);}
   check(std::equal(after.begin(),after.end(),staging));check(std::all_of(staging-16,staging,[](auto x){return x==0x5a;}));check(std::all_of(staging+after.size(),staging+after.size()+16,[](auto x){return x==0x5a;}));
  }
  std::copy(before.begin(),before.end(),staging);staging[2048]^=1;bool rejected=false;
  try{alpha::dreamcast::localize_resource_read(lba,sectors,base,memory);}catch(const std::runtime_error&){rejected=true;}check(rejected);
 }
 {
  alpha::dreamcast::LocalizationScope japanese(alpha::GameLanguage::Japanese,memory);std::copy(before.begin(),before.end(),staging);alpha::dreamcast::localize_resource_read(lba,sectors,base,memory);check(std::equal(before.begin(),before.end(),staging));
 }
 std::cout<<"{\"passed\":true,\"checks\":"<<checks<<",\"sector_chunk_sizes\":[1,7,64,127,560],\"english_exact_import\":true,\"japanese_unchanged\":true,\"out_of_range_writes\":0,\"modified_source_rejected\":true,\"gpu_visual_verification\":false}\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
