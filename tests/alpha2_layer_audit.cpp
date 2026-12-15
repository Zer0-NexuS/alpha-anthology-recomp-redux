// Private diagnostic: retain each native stage plane, without substituting art.
#include "../src/native_game.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
static void ppm(const std::filesystem::path &p,const uint32_t *pixels){
 std::ofstream f(p,std::ios::binary);f<<"P6\n384 224\n255\n";
 for(unsigned n=0;n<384*224;++n){auto c=pixels[n];char b[]={char(c),char(c>>8),char(c>>16)};f.write(b,3);}if(!f)throw std::runtime_error("Layer capture failed");
}
int main(int argc,char **argv)try{
 if(argc!=4||sodium_init()<0)return 2;auto assets=std::make_shared<alpha::Assets>(argv[1]);
 if(!assets->alpha2)throw std::runtime_error("Requires Alpha2 native resources");
 alpha::NativeGame game(assets);game.wideGameplay(false);auto &m=game.machine();
 std::filesystem::path out=argv[3];std::filesystem::create_directories(out);
 std::map<unsigned,rhk::net::Pads> inputs;std::ifstream f(argv[2]);std::string line;
 while(std::getline(f,line)){if(line.empty()||line[0]=='#')continue;std::istringstream row(line);unsigned n,p1,p2;if(row>>n>>std::hex>>p1>>p2)inputs[n]={p1,p2};}
 rhk::net::Pads pads{};for(unsigned n=0;n<=1400;++n){if(auto p=inputs.find(n);p!=inputs.end())pads=p->second;game.step(pads);}
 std::cout<<"NATIVE stage="<<m.Read16(0xff8100)/2<<" missing_objects="<<game.resourceMap().missing<<" truncated_objects="<<game.resourceMap().truncated<<" interpreted="<<m.cpu.interpreted<<"/"<<m.soundCpu.interpreted<<"\n";
 std::cout<<"CPSA";for(auto v:m.cpsA)std::cout<<" "<<std::hex<<v;std::cout<<"\nCPSB";for(auto v:m.cpsB)std::cout<<" "<<v;std::cout<<std::dec<<"\n";
 std::array<uint32_t,384*224> pixels;
 for(unsigned plane=0;plane<5;++plane){m.video.layerMask=plane==4?15:1u<<plane;for(unsigned y=0;y<224;++y)m.video.RenderLine(y,pixels.data()+384*y);ppm(out/("layer-"+std::to_string(plane)+".ppm"),pixels.data());}
 for(unsigned plane=0;plane<3;++plane){unsigned base=(unsigned(m.cpsA[1+plane])*256)&~0x3fffu&0x3ffff;std::map<uint16_t,unsigned> codes;
  for(unsigned at=base;at<base+0x4000;at+=4)++codes[uint16_t((m.videoRam[at]<<8)|m.videoRam[at+1])];
  std::cout<<"PLANE "<<plane<<" base="<<std::hex<<base;for(auto [code,count]:codes)std::cout<<" "<<code<<":"<<std::dec<<count<<std::hex;std::cout<<std::dec<<"\n";
 }
 return m.cpu.interpreted||m.soundCpu.interpreted?3:0;
}catch(const std::exception &e){std::cerr<<e.what()<<"\n";return 1;}
