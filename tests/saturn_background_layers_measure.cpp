// Developer measurement of retained original map art; no player code.
#define ALPHA_COMPOSITION_LIBRARY
#include "saturn_composition_shader.cpp"
#include <string>
int main(int argc,char**argv){std::printf("[");bool first=true;
 for(int a=1;a<argc;++a){std::string path=argv[a];std::ifstream in(path+".v2",std::ios::binary);char magic[8];in.read(magic,8);in.read((char*)regs.data(),sizeof(regs));in.read((char*)v2ram.data(),sizeof(v2ram));in.read((char*)cram.data(),sizeof(cram));if(!in||memcmp(magic,"AV2SNAP1",8))return 2;
  for(unsigned i=794;i<800;++i)regs[i]=0;unsigned mask=regs[0x20/2];if(!mask)continue;for(unsigned n=1;n<4;++n){if(!(mask&(1u<<n)))continue;auto original=regs;
  unsigned sx=n<2?0x70+n*16:0x90+(n-2)*4;regs[sx/2]=0;if(n<2)regs[(sx+2)/2]=0;
  unsigned ch=n<2?vr(0x28)>>(n*8):vr(0x2a)>>((n-2)*4);
  std::array<uint64_t,2048> hashes{};std::array<unsigned,2048> opaque{};
  for(int x=0;x<2048;++x){uint64_t hash=14695981039346656037ull;for(int y=0;y<224;++y){Dot d=n<2&&(ch&2)?bitmap_dot(n,int2(x,y),ch,vr(0x3c)):cell_dot(n,false,int2(x,y));uint c=d.opaque?argb(d.c):0u;opaque[x]+=d.opaque!=0;hash=(hash^c)*1099511628211ull;}hashes[x]=hash;}
  unsigned period=2048;for(unsigned p=8;p<2048;p+=8){bool same=true;for(unsigned x=p;x<2048;++x)if(hashes[x]!=hashes[x-p]){same=false;break;}if(same){period=p;break;}}
  if(!first)std::printf(",");first=false;std::printf("{\"path\":\"%s\",\"layer\":%u,\"period\":%u,\"occupied_runs\":[",path.c_str(),n,period);bool runfirst=true;
  for(unsigned x=0;x<period;){if(!opaque[x]){++x;continue;}unsigned start=x;while(x<period&&opaque[x])++x;if(!runfirst)std::printf(",");runfirst=false;std::printf("[%u,%u]",start,x-1);}
  std::printf("]}");regs=original;}
 }std::printf("]\n");return 0;}
