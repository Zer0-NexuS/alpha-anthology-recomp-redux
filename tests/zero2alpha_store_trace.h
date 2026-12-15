// Private direct-store tracing. Inject only into Zero2Alpha diagnostic units.
#pragma once
#include "../third_party/cps2recomp/runtime/native.h"
#include <cstdio>
namespace zero2trace {
inline unsigned field=0;
inline std::FILE* output=nullptr;
inline void record(cps2recomp::M68K& c,uint32_t address,uint32_t value,int width,const char*file,int line){
 if(output&&field>=1399&&field<=1402&&((address<0xff8414&&address+width>0xff8410)||(address<0xff8814&&address+width>0xff8810)))
  std::fprintf(output,"field=%u file=%s line=%d pc=%06x a6=%06x address=%06x width=%d value=%08x\n",field,file,line,c.pc,c.a[6],address,width,value);
}
inline void write8(cps2recomp::M68K& c,uint32_t a,uint32_t v,const char*f,int l){record(c,a,v,1,f,l);cps2recomp::native::W8(c,a,v);}
inline void write16(cps2recomp::M68K& c,uint32_t a,uint32_t v,const char*f,int l){record(c,a,v,2,f,l);cps2recomp::native::W16(c,a,v);}
inline void write32(cps2recomp::M68K& c,uint32_t a,uint32_t v,const char*f,int l){record(c,a,v,4,f,l);cps2recomp::native::W32(c,a,v);}
}
#define W8(c,a,v) zero2trace::write8(c,a,v,__FILE__,__LINE__)
#define W16(c,a,v) zero2trace::write16(c,a,v,__FILE__,__LINE__)
#define W32(c,a,v) zero2trace::write32(c,a,v,__FILE__,__LINE__)
