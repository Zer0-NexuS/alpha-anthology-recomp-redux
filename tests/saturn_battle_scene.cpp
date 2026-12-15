// Phase classification against retained original stage graphics, not a CPU state replay.
extern "C" {
#include "battle_layout.h"
}
#include <cstdio>
#include <fstream>
#include <memory>
#include <stdexcept>
int main(int argc,char**argv)try{
 unsigned cases=0,checks=0;
 for(int i=1;i<argc;++i){auto s=std::make_unique<saturn>();std::ifstream f(argv[i],std::ios::binary);f.read(reinterpret_cast<char*>(s.get()),sizeof(*s));if(!f)throw std::runtime_error("Invalid graphics fixture");
  auto expect=[&](bool v){++checks;if(!v)throw std::runtime_error("Stage/demo presentation classification failed");};
  unsigned mask=alpha_saturn_far_backdrop(s.get(),512);expect(mask!=0);expect(alpha_saturn_far_backdrop(s.get(),384)==0);
  s->wram_h[0x5da75]=8;s->wram_h[0x5da78]=0;s->wram_h[0x5da79]=1;s->wram_h[0x5da7d]=1;s->wram_h[0x5da81]=0;
  expect(alpha_saturn_far_backdrop(s.get(),512)==mask);expect(alpha_saturn_far_backdrop(s.get(),384)==0);
  for(unsigned mode:{4u,6u,10u}){s->wram_h[0x5da75]=mode;expect(alpha_saturn_far_backdrop(s.get(),512)==0);}
  s->wram_h[0x5da75]=8;s->wram_h[0x5da7d]=0;expect(alpha_saturn_far_backdrop(s.get(),512)==0);
  s->wram_h[0x5da7d]=1;s->wram_h[0x5da81]=1;expect(alpha_saturn_far_backdrop(s.get(),512)==0);
  ++cases;
 }
 if(cases!=33)throw std::runtime_error("Expected all 33 stage paths");std::printf("{\"passed\":true,\"stage_paths\":%u,\"checks\":%u,\"graphics_only\":true}\n",cases,checks);return 0;
}catch(const std::exception&e){std::fprintf(stderr,"%s\n",e.what());return 1;}
