// Developer-only literal HLSL evaluation against the independent compositor.
// Never linked into the Windows player. Inputs are captured GPU resource data.
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <vector>
extern "C" {
#include "saturn.h"
}
using uint=std::uint32_t;
struct float2;
struct int2 {int x,y;int2()=default;int2(int a,int b):x(a),y(b){};explicit int2(float2);};
struct uint2 {uint x,y;explicit uint2(int2 a):x(a.x),y(a.y){};uint2(uint a,uint b):x(a),y(b){}};
struct float2 {float x,y;float2()=default;float2(float a,float b):x(a),y(b){};explicit float2(int2 a):x(a.x),y(a.y){}};
int2::int2(float2 a):x(int(a.x)),y(int(a.y)){}
struct bool2 {bool x,y;};
bool2 operator==(float2 a,float2 b){return {a.x==b.x,a.y==b.y};}
bool2 operator<(float2 a,float2 b){return {a.x<b.x,a.y<b.y};}
bool all(bool2 a){return a.x&&a.y;}
float2 operator+(float2 a,float2 b){return {a.x+b.x,a.y+b.y};}
float2 operator-(float2 a,float2 b){return {a.x-b.x,a.y-b.y};}
float2 operator*(float2 a,float b){return {a.x*b,a.y*b};}
float2 operator/(float2 a,float b){return {a.x/b,a.y/b};}
float2 abs(float2 a){return {std::abs(a.x),std::abs(a.y)};}
float2 lerp(float2 a,float2 b,float t){return a+(b-a)*t;}
int2 operator-(int2 a,int2 b){return {a.x-b.x,a.y-b.y};}
int2 operator/(int2 a,int b){return {a.x/b,a.y/b};}
int2& operator-=(int2& a,int2 b){a=a-b;return a;}
uint2 operator*(uint2 a,uint b){return {a.x*b,a.y*b};}
uint2 operator/(uint2 a,uint b){return {a.x/b,a.y/b};}
struct int3 {int r,g,b;int3(int x,int y,int z):r(x),g(y),b(z){}};
struct uint3 {uint r,g,b;uint3(uint x,uint y,uint z):r(x),g(y),b(z){}};
uint3 operator<<(uint3 a,unsigned b){return {a.r<<b,a.g<<b,a.b<<b};}
uint3 operator>>(uint3 a,unsigned b){return {a.r>>b,a.g>>b,a.b>>b};}
uint3 operator|(uint3 a,uint3 b){return {a.r|b.r,a.g|b.g,a.b|b.b};}
struct float3 {float r,g,b;float3()=default;float3(float x,float y,float z):r(x),g(y),b(z){};explicit float3(uint3 a):r(a.r),g(a.g),b(a.b){};explicit float3(int3 a):r(a.r),g(a.g),b(a.b){}};
float3 operator+(float3 a,float3 b){return {a.r+b.r,a.g+b.g,a.b+b.b};}
float3 operator-(float3 a,float3 b){return {a.r-b.r,a.g-b.g,a.b-b.b};}
float3 operator*(float3 a,float b){return {a.r*b,a.g*b,a.b*b};}
float3 operator/(float3 a,float b){return {a.r/b,a.g/b,a.b/b};}
float3 min(float3 a,float3 b){return {std::min(a.r,b.r),std::min(a.g,b.g),std::min(a.b,b.b)};}
float3 round(float3 a){return {std::round(a.r),std::round(a.g),std::round(a.b)};}
float3 floor(float3 a){return {std::floor(a.r),std::floor(a.g),std::floor(a.b)};}
float3 clamp(float3 a,float3 lo,float3 hi){return {std::clamp(a.r,lo.r,hi.r),std::clamp(a.g,lo.g,hi.g),std::clamp(a.b,lo.b,hi.b)};}
float clamp(float a,double lo,double hi){return float(std::clamp(double(a),lo,hi));}
using std::min;using std::max;using std::clamp;
float asfloat(uint value){return std::bit_cast<float>(value);}
struct float4 {float3 rgb;float a;float4()=default;float4(float r,float g,float b,float alpha):rgb(r,g,b),a(alpha){};float4(float3 c,float alpha):rgb(c),a(alpha){}};
struct Image {unsigned width=0;std::vector<float4> pixels;float4& operator[](int2 p){return pixels.at(std::size_t(p.y)*width+p.x);}};
static std::array<uint,131072> v2ram;
static std::array<uint,1024> cram;
static std::array<uint,800> regs;
static std::array<uint,262144> fb{},meshfb{};
static Image scanout;
#include "composition_kernel.inc"
static uint argb(float3 a){auto byte=[](float v){return uint(std::lround(std::clamp(v,0.0f,1.0f)*255.0f));};return 0xff000000u|(byte(a.r)<<16)|(byte(a.g)<<8)|byte(a.b);}
#ifndef ALPHA_COMPOSITION_LIBRARY
int main(int argc,char **argv){
 uint64_t comparisons=0,differences=0,large=0;unsigned cases=0,hardwareCases=0;
 for(int file=1;file<argc;++file){
  std::ifstream in(argv[file],std::ios::binary);char magic[8];in.read(magic,8);const bool hardware=!std::memcmp(magic,"AGPUSN01",8);if(!hardware&&std::memcmp(magic,"AV2SNAP1",8))return 2;
  std::array<uint,4> header{};if(hardware)in.read(reinterpret_cast<char*>(header.data()),sizeof(header));
  in.read(reinterpret_cast<char*>(regs.data()),sizeof(regs));in.read(reinterpret_cast<char*>(v2ram.data()),sizeof(v2ram));in.read(reinterpret_cast<char*>(cram.data()),sizeof(cram));if(!in)return 2;
  auto *s=static_cast<saturn*>(std::calloc(1,sizeof(saturn)));if(!s)return 2;for(unsigned i=0;i<256;++i)s->vdp2_reg[i]=uint16_t(regs[i]);std::memcpy(s->vdp2_vram,v2ram.data(),sizeof(v2ram));std::memcpy(s->cram,cram.data(),sizeof(cram));
  const unsigned w=hardware?header[0]:regs[786],h=hardware?header[1]:regs[787];if(w<1||w>704||h<1||h>512)return 2;
  std::vector<uint> expected(std::size_t(w)*h);
  if(hardware){
   if(regs[256]!=w||regs[257]!=h)return 2;
   in.read(reinterpret_cast<char*>(fb.data()),sizeof(fb));in.read(reinterpret_cast<char*>(meshfb.data()),sizeof(meshfb));in.read(reinterpret_cast<char*>(expected.data()),std::streamsize(expected.size()*4));if(!in)return 2;++hardwareCases;
  }else{
   fb.fill(0);meshfb.fill(0);regs[256]=w;regs[257]=h;regs[784]=regs[785]=0;regs[789]=regs[792]=0;regs[260]&=0x1fu;regs[269]=regs[270]=1;s->layer_mask=regs[260];s->layer_lock=1;s->vdp2_vram_epoch=s->cram_epoch=cases+1;
   vdp2_render(s,expected.data(),int(w),int(h),0);
  }
  ++cases;scanout.width=w;scanout.pixels.resize(std::size_t(w)*h);
  for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){rotation_bank=0;hlsl_compose(uint3(x,y,0));uint actual=argb(scanout.pixels[y*w+x].rgb),want=expected[y*w+x];++comparisons;
   if(actual!=want){++differences;unsigned error=0;for(unsigned shift:{0u,8u,16u})error=std::max(error,unsigned(std::abs(int((actual>>shift)&255)-int((want>>shift)&255))));if(error>1){if(large<8)std::fprintf(stderr,"COMPOSITION_DIFFERENCE file=%s x=%u y=%u actual=%08x expected=%08x colour_mode=%04x bgon=%04x ccctl=%04x\n",argv[file],x,y,actual,want,regs[7],regs[0x20/2],regs[0xec/2]);++large;}}
  }
  if(std::getenv("ALPHA_BG_IMAGES")){
   for(unsigned kind=0;kind<2;++kind){std::ofstream out(std::string(argv[file])+(kind?".hlsl.ppm":".reference.ppm"),std::ios::binary);out<<"P6\n"<<w<<' '<<h<<"\n255\n";for(unsigned i=0;i<w*h;++i){uint c=kind?argb(scanout.pixels[i].rgb):expected[i];char pixel[]{char(c>>16),char(c>>8),char(c)};out.write(pixel,3);}}
  }
  std::fprintf(stderr,"COMPOSITION_CASE file=%s width=%u height=%u bgon=%04x colours=%04x\n",argv[file],w,h,regs[0x20/2],regs[0x28/2]);std::free(s);
 }
 std::printf("{\"passed\":%s,\"captured_cases\":%u,\"hardware_capture_cases\":%u,\"pixel_comparisons\":%llu,\"differences\":%llu,\"differences_above_one_channel_unit\":%llu,\"actual_gpu_execution\":false,\"scope\":\"AV2SNAP1: background HLSL versus independent C compositor; AGPUSN01: literal full-scene HLSL versus captured hardware resources/output\"}\n",large?"false":"true",cases,hardwareCases,(unsigned long long)comparisons,(unsigned long long)differences,(unsigned long long)large);return large?1:0;
}
#endif
