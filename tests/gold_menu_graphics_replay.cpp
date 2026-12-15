// Private graphics diagnosis only: resumed state, one additional native field.
// Never count this as a cold controller acceptance run or Windows FPS evidence.
#include "../src/scene_composition.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
static void ppm(const std::string&path,const uint32_t*p,unsigned w){std::ofstream o(path,std::ios::binary);o<<"P6\n"<<w<<" 224\n255\n";for(unsigned n=0;n<w*224;++n){char b[]={char(p[n]),char(p[n]>>8),char(p[n]>>16)};o.write(b,3);}}
int main(int argc,char**argv)try{
 if(argc<4||sodium_init()<0)return 2;
 auto a=std::make_shared<alpha::Assets>(argv[1]);if(!a->gold)throw std::runtime_error("Requires Gold");alpha::NativeGame g(a);
 std::ifstream f(argv[2],std::ios::binary);std::vector<uint8_t>b((std::istreambuf_iterator<char>(f)),{});g.load(b);g.machine().drawing=true;alpha::WideScene s;s.step(g,{});auto&m=g.machine();
 ppm(std::string(argv[3])+"-wide.ppm",s.picture().pixels.data(),512);ppm(std::string(argv[3])+"-original.ppm",m.Picture(),384);
 std::vector<uint32_t> image(512*224);auto&v=m.video;v.wide={};v.wide.side=64;v.placeObject={};v.markObjects=false;
 if(argc>4)v.wide.scroll[1]=std::stoi(argv[4]);if(argc>5)v.wide.scroll[2]=std::stoi(argv[5]);
 cps2recomp::Video::LayerLine probes[3][224];v.layerProbe=probes;
 for(unsigned layer=0;layer<4;++layer){v.layerMask=layer?2u<<(layer-1):15u;for(unsigned row=0;row<224;++row)v.RenderLine(row,image.data()+row*512);ppm(std::string(argv[3])+"-layer"+std::to_string(layer)+".ppm",image.data(),512);if(layer)std::cout<<"LAYER "<<layer<<" row100="<<probes[layer-1][100].row<<" left="<<probes[layer-1][100].left<<" first="<<probes[layer-1][100].first<<" last="<<probes[layer-1][100].last<<'\n';}
 v.layerProbe=nullptr;
 for(unsigned i=0;i<32;++i)std::cout<<"CPSA "<<i<<' '<<std::hex<<m.cpsA[i]<<std::dec<<'\n';
 std::cout<<"PRIVATE_RESUMED_GRAPHICS field="<<m.frame<<" mode="<<m.Read16(0xff8000)<<","<<m.Read16(0xff8004)<<","<<m.Read16(0xff8008)<<" interpreted="<<m.cpu.interpreted<<"/"<<m.soundCpu.interpreted<<'\n';
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
