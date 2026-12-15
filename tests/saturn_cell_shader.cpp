// Reuse only the literal shader math/resource shims; the bitmap test does not run.
#define main alpha_unused_bitmap_test
#include "saturn_bitmap_shader.cpp"
#undef main
int main(){
 auto *s=static_cast<saturn*>(std::calloc(1,sizeof(saturn)));if(!s)return 2;
 uint seed=0x9125a53u;
 for(auto& b:s->vdp2_vram){seed=seed*1664525u+1013904223u;b=seed>>24;}
 for(auto& b:s->cram){seed=seed*1664525u+1013904223u;b=seed>>24;}
 for(uint y=0;y<512;++y){auto *p=s->vdp2_vram+0x60000+y*12;be32(p,uint(int(y*3)-128)<<8);be32(p+4,y*128);be32(p+8,(128+(y%3)*64)<<8);}
 std::memcpy(v2ram.data(),s->vdp2_vram,VDP2_VRAM_SZ);std::memcpy(cram.data(),s->cram,CRAM_SIZE);
 uint64_t comparisons=0,failures=0;unsigned configurations=0;
 const unsigned sxr[4]={0x70,0x80,0x90,0x94},syr[4]={0x74,0x84,0x92,0x96};
 for(unsigned n=0;n<4;++n)for(unsigned colour=0;colour<(n<2?5u:2u);++colour)
 for(unsigned large:{0u,1u})for(unsigned pnc:{0u,0x8000u,0x8023u,0xc037u})
 for(unsigned plane:{0u,1u,3u})for(unsigned scroll:{0u,511u,1023u})for(unsigned lines:{0u,14u}){
  if(n>=2&&lines)continue;
  std::memset(s->vdp2_reg,0,sizeof(s->vdp2_reg));s->vdp2_reg[0]=0x8001;s->vdp2_reg[0x20/2]=0xf0f;s->vdp2_reg[0x0e/2]=0x1000;
  if(n<2)s->vdp2_reg[0x28/2]=((colour<<4)|large)<<(n*8);
  else s->vdp2_reg[0x2a/2]=((colour<<1)|large)<<((n-2)*4);
  s->vdp2_reg[(0x30+n*2)/2]=pnc;s->vdp2_reg[0x3a/2]=plane<<(n*2);
  s->vdp2_reg[(0x40+n*4)/2]=0x1230;s->vdp2_reg[(0x42+n*4)/2]=0x2718;
  s->vdp2_reg[0xe4/2]=3u<<(n*4);s->vdp2_reg[sxr[n]/2]=scroll;s->vdp2_reg[syr[n]/2]=17;
  if(n<2){unsigned zx=n?0x88:0x78,zy=n?0x8c:0x7c;s->vdp2_reg[zx/2]=s->vdp2_reg[zy/2]=1;s->vdp2_reg[(zx+2)/2]=0x4000;s->vdp2_reg[(zy+2)/2]=0x8000;s->vdp2_reg[(sxr[n]+2)/2]=0x4000;s->vdp2_reg[0x9a/2]=lines<<(n*8);s->vdp2_reg[(0xa0+n*4)/2]=3;}
  for(unsigned i=0;i<256;++i)regs[i]=s->vdp2_reg[i];regs[262]=regs[263]=regs[264]=regs[265]=0;
  alpha_bitmap_reference_begin(s,int(n));++configurations;
  for(int y=0;y<224;y+=29)for(int x=-80;x<640;x+=17){
   int opaque=0;uint expected=alpha_bitmap_reference_dot(x,y,&opaque);Dot actual=cell_dot(int(n),false,int2(x,y));
   uint p=0xff000000u|(uint(std::lround(actual.c.r*255.0f))<<16)|(uint(std::lround(actual.c.g*255.0f))<<8)|uint(std::lround(actual.c.b*255.0f));
   ++comparisons;if(actual.opaque!=opaque||(opaque&&p!=expected)){
    if(!failures)std::fprintf(stderr,"CELL_FIRST_DIFFERENCE n=%u colour=%u large=%u pnc=%04x plane=%u scroll=%u lines=%u x=%d y=%d actual=%08x expected=%08x opaque=%d/%d\n",n,colour,large,pnc,plane,scroll,lines,x,y,p,expected,actual.opaque,opaque);++failures;
   }
  }
 }
 std::printf("{\"passed\":%s,\"configurations\":%u,\"pixel_comparisons\":%llu,\"differences\":%llu,\"literal_hlsl_algorithm\":true,\"independent_c_reference\":true,\"actual_gpu_execution\":false}\n",failures?"false":"true",configurations,(unsigned long long)comparisons,(unsigned long long)failures);std::free(s);return failures?1:0;
}
