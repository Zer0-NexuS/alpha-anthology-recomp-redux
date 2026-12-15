// Developer-only evaluation of the literal HLSL bitmap algorithm against the
// independent C sampler. This is not a GPU renderer or a player fallback.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
extern "C" {
#include "saturn.h"
void alpha_bitmap_reference_begin(saturn*,int);
uint32_t alpha_bitmap_reference_dot(int,int,int*);
}
using uint=uint32_t;
struct int2{int x,y;int2(int a,int b):x(a),y(b){}};
struct int3{int r,g,b;int3(int x,int y,int z):r(x),g(y),b(z){}};
struct uint3{uint r,g,b;uint3(uint x,uint y,uint z):r(x),g(y),b(z){}};
uint3 operator<<(uint3 a,unsigned n){return {a.r<<n,a.g<<n,a.b<<n};}
uint3 operator>>(uint3 a,unsigned n){return {a.r>>n,a.g>>n,a.b>>n};}
uint3 operator|(uint3 a,uint3 b){return {a.r|b.r,a.g|b.g,a.b|b.b};}
struct float3{float r,g,b;float3()=default;float3(float x,float y,float z):r(x),g(y),b(z){};explicit float3(uint3 v):r(v.r),g(v.g),b(v.b){};explicit float3(int3 v):r(v.r),g(v.g),b(v.b){}};
float3 operator+(float3 a,float3 b){return {a.r+b.r,a.g+b.g,a.b+b.b};}
float3 operator-(float3 a,float3 b){return {a.r-b.r,a.g-b.g,a.b-b.b};}
float3 operator*(float3 a,float b){return {a.r*b,a.g*b,a.b*b};}
float3 operator/(float3 a,float b){return {a.r/b,a.g/b,a.b/b};}
float3 min(float3 a,float3 b){return {std::min(a.r,b.r),std::min(a.g,b.g),std::min(a.b,b.b)};}
float3 clamp(float3 a,float3 b,float3 c){return {std::clamp(a.r,b.r,c.r),std::clamp(a.g,b.g,c.g),std::clamp(a.b,b.b,c.b)};}
float3 round(float3 a){return {std::round(a.r),std::round(a.g),std::round(a.b)};}
float3 floor(float3 a){return {std::floor(a.r),std::floor(a.g),std::floor(a.b)};}
using std::min;using std::max;
static std::array<uint,131072> v2ram;
static std::array<uint,1024> cram;
static std::array<uint,800> regs;
#include "bitmap_kernel.inc"
static void be32(uint8_t *p,uint v){p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;}
int main(){
 auto *s=static_cast<saturn*>(std::calloc(1,sizeof(saturn)));if(!s)return 2;
 uint seed=0x7351284u;
 for(auto& b:s->vdp2_vram){seed=seed*1664525u+1013904223u;b=seed>>24;}
 for(auto& b:s->cram){seed=seed*1664525u+1013904223u;b=seed>>24;}
 for(uint y=0;y<512;++y){auto *p=s->vdp2_vram+0x60000+y*12;be32(p,uint(int(y*3)-128)<<8);be32(p+4,y*128);be32(p+8,(128+(y%3)*64)<<8);}
 for(uint i=0;i<1024;++i)be32(s->vdp2_vram+0x50000+i*4,((i*17u)&511u)<<16);
 std::memcpy(v2ram.data(),s->vdp2_vram,VDP2_VRAM_SZ);std::memcpy(cram.data(),s->cram,CRAM_SIZE);
 uint64_t comparisons=0,failures=0;unsigned configurations=0;
 for(unsigned colour=0;colour<5;++colour)for(unsigned bank:{0u,3u})for(unsigned n=0;n<2;++n)
 for(unsigned scroll:{0u,383u,511u,1023u})for(unsigned lines:{0u,2u,4u,8u,14u})for(unsigned interval:{0u,2u})for(int vslot:{-1,0,3})for(unsigned mode=0;mode<3;++mode)for(unsigned size=0;size<4;++size){
  std::memset(s->vdp2_reg,0,sizeof(s->vdp2_reg));s->vdp2_reg[0]=0x8001;s->vdp2_reg[0x20/2]=0x303;s->vdp2_reg[0x0e/2]=mode<<12;
  s->vdp2_reg[0x28/2]=((colour<<4)|2u|(size<<2))<<(n*8);s->vdp2_reg[0x2c/2]=bank<<(n*8);
  const unsigned sx=n?0x80:0x70,sy=n?0x84:0x74,zx=n?0x88:0x78,zy=n?0x8c:0x7c;
  s->vdp2_reg[sx/2]=scroll;s->vdp2_reg[sy/2]=7;s->vdp2_reg[zx/2]=1;s->vdp2_reg[zy/2]=1;
  s->vdp2_reg[0x9a/2]=(lines|(interval<<4)|(vslot>=0?1u:0u))<<(n*8);s->vdp2_reg[(0xa0+n*4)/2]=3;
  s->vdp2_reg[0x9c/2]=2;s->vdp2_reg[0x9e/2]=0x8000;
  if(vslot>=0)s->vdp2_reg[(0x10+unsigned(vslot/4)*2)/2]=(n?13u:12u)<<((3-unsigned(vslot%4))*4);
  for(unsigned i=0;i<256;++i)regs[i]=s->vdp2_reg[i];
  regs[262]=0x50000;regs[263]=vslot>=0?4u:0u;regs[264]=regs[265]=0;
  if(vslot>=0)regs[264+n]=((vslot>=3?1u:0u)<<20)|((n==0&&vslot>=2?1u:0u)<<21);
  alpha_bitmap_reference_begin(s,int(n));++configurations;
  for(int y=0;y<224;y+=29)for(int x=-80;x<640;x+=17){
   int opaque=0;uint expected=alpha_bitmap_reference_dot(x,y,&opaque);Dot actual=bitmap_dot(int(n),int2(x,y),(regs[0x28/2]>>(n*8)),regs[0x3c/2]);
   uint p=0xff000000u|(uint(std::lround(actual.c.r*255.0f))<<16)|(uint(std::lround(actual.c.g*255.0f))<<8)|uint(std::lround(actual.c.b*255.0f));
   ++comparisons;if(actual.opaque!=opaque||(opaque&&p!=expected)){
    if(!failures)std::fprintf(stderr,"BITMAP_FIRST_DIFFERENCE colour=%u bank=%u n=%u scroll=%u lines=%u cram_mode=%u size=%u x=%d y=%d actual=%08x expected=%08x opaque=%d/%d\n",colour,bank,n,scroll,lines,mode,size,x,y,p,expected,actual.opaque,opaque);++failures;
   }
  }
 }
 std::printf("{\"passed\":%s,\"configurations\":%u,\"pixel_comparisons\":%llu,\"differences\":%llu,\"literal_hlsl_algorithm\":true,\"independent_c_reference\":true,\"actual_gpu_execution\":false}\n",failures?"false":"true",configurations,(unsigned long long)comparisons,(unsigned long long)failures);std::free(s);return failures?1:0;
}
