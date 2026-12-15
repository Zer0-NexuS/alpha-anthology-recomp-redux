// Original OPTION C compiled to native C++, compared with retained source vectors.
// No frontend, synthetic UI, emulation wrapper or player-runtime FPS claim.
#include "../cache/aot/native_options_gold/original_menu.h"
#include <fstream>
#include <iostream>
#include <map>
#include <vector>
using alpha::native_options::Context;
struct Memory {
 std::map<uint32_t,uint8_t> bytes;
 uint64_t read(uint32_t a,unsigned n){uint64_t v=0;for(unsigned i=0;i<n;++i){auto p=bytes.find(a+i);if(p==bytes.end())throw std::runtime_error("Original source read uninitialized native menu data");v|=uint64_t(p->second)<<(8*i);}return v;}
 void write(uint32_t a,uint64_t v,unsigned n){for(unsigned i=0;i<n;++i)bytes[a+i]=v>>(8*i);}
 void bind(Context&c){c.read=[this](uint32_t a,unsigned n){return read(a,n);};c.write=[this](uint32_t a,uint64_t v,unsigned n){write(a,v,n);};}
};
static void run(Context&c,uint32_t from,uint32_t to){c.pc=from;for(unsigned i=0;c.pc!=to;++i){if(i>10000||!alpha::native_options::gold::dispatch(c))throw std::runtime_error("Unbound original-menu target reached during bounded vector");}}
int main(int argc,char**argv)try{
 if(argc!=2)return 2;std::ifstream f(argv[1],std::ios::binary);std::vector<uint8_t>v((std::istreambuf_iterator<char>(f)),{});
 if(v.size()<20||std::string(v.begin(),v.begin()+8)!="GLDOPT02")throw std::runtime_error("Original Gold source vectors missing");
 auto u32=[&](unsigned n){return uint32_t(v[n])|uint32_t(v[n+1])<<8|uint32_t(v[n+2])<<16|uint32_t(v[n+3])<<24;};
 const auto count=u32(8);if(count!=4800)throw std::runtime_error("Original scalar vector count differs");
 for(unsigned n=0;n<count;++n){Memory m;Context c;m.bind(c);m.write(0x70001114,0x1000000,4);m.write(0x19e438,0x2000000,4);auto row=v.data()+20+n*13;
  for(unsigned i=0;i<6;++i)m.write(0x2001cac+i,row[i],1);run(c,0x4b96b4,0x4b9768);
  unsigned i=6;for(unsigned offset:{0xa0,0xa1,0xa2,0xa3,0xa4,0xbb,0x98})if(m.read(0x1000000+offset,1)!=row[i++])throw std::runtime_error("Compiled original scalar import differs from source instruction oracle");
 }
 unsigned toggles=0;
 for(unsigned page=0;page<2;++page)for(unsigned bit=0;bit<(page?6:8);++bit)for(unsigned initial=0;initial<256;++initial){Memory m;Context c;m.bind(c);c.put(29,0x3000000);m.write(0x3000030,0x4000000,4);
  m.write(0x4000006,bit,1);m.write(0x4000007,page,1);m.write(0x19e438,0x2000000,4);m.write(0x2001cb6+page,initial,1);
  run(c,0x4b54b4,0x4b54f8);if(m.read(0x2001cb6+page,1)!=(initial^(1u<<bit)))throw std::runtime_error("Compiled original extra-option toggle differs");++toggles;
 }
 std::cout<<"ORIGINAL_NATIVE_OPTION_C scalar_source_vectors="<<count<<" extra_toggle_vectors="<<toggles<<" no_runtime_instruction_decoder=true original_menu_visuals_not_yet_restored=true\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
