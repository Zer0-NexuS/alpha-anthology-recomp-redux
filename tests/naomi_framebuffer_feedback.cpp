#include "framebuffer_feedback.h"
#include "dream/runtime/mem/dc_memory.h"
#include <iostream>
#include <vector>
int main()try{
 unsigned cases=0;
 for(unsigned size:{8u<<20,16u<<20})for(unsigned fmt=0;fmt<6;++fmt)
 for(unsigned width:{1u,3u,13u,640u})for(unsigned modulus:{0u,1u,17u})
 for(unsigned address:{0u,1u,2u,3u,0x3ffff1u,0x400001u,size-4096})for(bool texture:{false,true}){
  dream::render::FramebufferInfo f;f.address=address;f.width=width;f.height=5;f.modulus=modulus;f.format=dream::render::FramebufferFormat(fmt);f.texture=texture;
  unsigned bpp=fmt==2?3:fmt==3?4:2,row=width*bpp,stride=(width+modulus)*bpp;if(address+stride*f.height>size)continue;
  std::vector<std::uint32_t> encoded((row*f.height+3)/4);for(unsigned i=0;i<encoded.size();++i)encoded[i]=i*0x9e3779b9u+0xabcdef01u;
  std::vector<std::uint8_t> expected(size,0x6b),actual(expected);auto* source=reinterpret_cast<const std::uint8_t*>(encoded.data());
  for(unsigned y=0;y<f.height;++y)for(unsigned x=0;x<row;++x){unsigned a=address+y*stride+x;expected[texture?a:dream::mem::DcMemory::vram_map32(a,size)]=source[y*row+x];}
  alpha::naomi::copy_encoded_feedback(actual,f,encoded);if(actual!=expected)throw std::runtime_error("Encoded VRAM copy differs from original byte mapper");++cases;
 }
 bool rejected=false;try{std::vector<std::uint8_t> v(16u<<20);dream::render::FramebufferInfo f;alpha::naomi::copy_encoded_feedback(v,f,{});}catch(...){rejected=true;}
 if(!rejected)throw std::runtime_error("Truncated feedback accepted");
 std::cout<<"{\"passed\":true,\"byte_exact_cases\":"<<cases<<",\"formats\":6,\"bank_boundaries\":true,\"unaligned_rows\":true,\"pixel_conversion\":false}\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
