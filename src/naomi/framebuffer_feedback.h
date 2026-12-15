#pragma once
#include "dream/render/framebuffer.h"
#include <cstring>
#include <span>
#include <stdexcept>
namespace alpha::naomi {
// Copies already GPU-encoded bytes; this performs no pixel conversion. In the
// 32-bit VRAM view each aligned word is contiguous, even across bank changes.
inline void copy_encoded_feedback(std::span<std::uint8_t> video,const dream::render::FramebufferInfo& f,std::span<const std::uint32_t> encoded){
 const unsigned fmt=unsigned(f.format),bpp=fmt==2?3:fmt==3?4:2;
 const std::uint64_t row=std::uint64_t(f.width)*bpp,stride=(std::uint64_t(f.width)+f.modulus)*bpp;
 if(fmt>5||!f.width||!f.height||encoded.size()!=(row*f.height+3)/4||std::uint64_t(f.address)+stride*f.height>video.size())
  throw std::runtime_error("Invalid NAOMI GPU memory feedback");
 const auto* bytes=reinterpret_cast<const std::uint8_t*>(encoded.data());
 if(f.texture&&f.modulus==0){std::memcpy(video.data()+f.address,bytes,row*f.height);return;}
 constexpr unsigned bankBit=0x400000,offsetBits=(bankBit-1)&~3u;
 const unsigned staticBits=(unsigned(video.size())-1)-(bankBit*2-1)+3;
 auto mapped=[&](unsigned address){return (address&staticBits)|((address&offsetBits)*2)|((address&bankBit)/bankBit*4);};
 for(unsigned y=0;y<f.height;++y){unsigned address=f.address+unsigned(y*stride),x=0;const auto* source=bytes+y*row;
  if(f.texture){std::memcpy(video.data()+address,source,row);continue;}
  while(x<row&&(address&3)){video[mapped(address++)]=source[x++];}
  while(x+4<=row){std::memcpy(video.data()+mapped(address),source+x,4);address+=4;x+=4;}
  while(x<row){video[mapped(address++)]=source[x++];}
 }
}
}
