// Original-controller Gold hidden-form audit. No RAM edits or resumed state.
#include "../src/scene_composition.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <sstream>
#include <map>
#include "gold_selection_oracle155.h"
static void ppm(const std::filesystem::path&p,const uint32_t*b,int width=512){std::ofstream o(p,std::ios::binary);o<<"P6\n"<<width<<" 224\n255\n";for(int i=0;i<width*224;++i){char c[]={char(b[i]),char(b[i]>>8),char(b[i]>>16)};o.write(c,3);}}
int main(int argc,char**argv)try{
 if(argc<4||sodium_init()<0)return 2;auto assets=std::make_shared<alpha::Assets>(argv[1]);if(!assets->gold)throw std::runtime_error("Gold required");auto out=std::filesystem::path(argv[3]);std::filesystem::create_directories(out);
 for(auto spec:{std::array<unsigned,3>{2,5,20},std::array<unsigned,3>{10,1,24},std::array<unsigned,3>{10,2,30}}){
  auto[hero,taps,expected]=spec;if(argc>4&&expected!=std::stoul(argv[4]))continue;std::ifstream input(std::filesystem::path(argv[2])/(std::to_string(hero)+".txt"));std::string line;std::map<unsigned,rhk::net::Pads>events;unsigned confirm=~0u;
  while(std::getline(input,line)){std::istringstream s(line);unsigned f,a,b;if(s>>f>>std::hex>>a>>b){events[f]={a,b};if(f>550&&(a&16)&&(b&16))confirm=std::min(confirm,f);}}
  if(confirm==~0u)throw std::runtime_error("Original confirmation missing");alpha::NativeGame g(assets);g.wideGameplay(true);g.machine().drawing=false;alpha::WideScene scene;rhk::net::Pads pads{};unsigned choose=confirm+20*taps+20;
  std::ofstream log(out/(std::to_string(expected)+".txt"));GoldSelectionOracle155 oracle,vsInventory;
  for(unsigned f=0;f<choose+1200;++f){
   if(f<confirm){if(auto it=events.find(f);it!=events.end())pads=it->second;}
   else {pads={};if(f<confirm+20*taps&&(f-confirm)%20<3)pads={0x400,0x400};if(f>=choose&&f<choose+3)pads={16,16};if(f>=choose+30&&f<choose+33)pads={16,16};}
   g.machine().drawing=f==choose-1||f==choose+240||f==choose+900;if(f==choose-1)oracle.begin(g.machine());scene.step(g,pads,[&](int y){if(f==choose-1)oracle.row(g.machine(),y);if(f==choose+240)vsInventory.row(g.machine(),y);});auto&m=g.machine();if(f==choose-1){{std::ofstream list(out/(std::to_string(expected)+"-objects.txt"));for(auto[t,a,x,y]:oracle.objects)list<<std::hex<<t<<' '<<a<<std::dec<<' '<<x<<' '<<y<<'\n';}
   std::cout<<"HIDDEN_SOURCE_BANK "<<expected<<" "<<std::hex<<oracle.minimum<<" "<<oracle.maximum<<" actor "<<oracle.actorMinimum<<" "<<oracle.actorMaximum<<std::dec<<std::endl;auto count=oracle.check(scene.picture().pixels);std::cout<<"GOLD_HIDDEN_INK expected="<<expected<<" exact_pixels="<<count<<" portrait_tiles="<<std::hex<<oracle.minimum<<".."<<oracle.maximum<<" actor "<<oracle.actorMinimum<<" "<<oracle.actorMaximum<<std::dec<<std::endl;}
   if(f>=confirm-1&&f<choose&&((f-confirm)%20<5||(f-confirm)%20==10)){for(unsigned a:{0xff8400u,0xff8800u}){auto o=0xff0000u|m.Read16(a+0x36);log<<" DETAIL player="<<std::hex<<a<<" ptr="<<o<<" xyForm="<<unsigned(m.Read8(o+0x54))<<','<<unsigned(m.Read8(o+0x55))<<','<<unsigned(m.Read8(o+0x59))<<" input="<<m.Read16(a+0x9a)<<','<<m.Read16(a+0x9c)<<" random="<<unsigned(m.Read8(a+0x277))<<" human="<<unsigned(m.Read8(a+0xa4))<<" humanMask="<<unsigned(m.Read8(0xff80a9))<<std::dec<<'\n';}}
   if(f>=confirm-1&&f<choose&&((f-confirm)%20<5||(f-confirm)%20==10))log<<f<<' '<<unsigned(m.Read8(0xff8483))<<' '<<unsigned(m.Read8(0xff8883))<<' '<<m.Read16(0xff8000)<<' '<<m.Read16(0xff8004)<<' '<<m.Read16(0xff8008)<<'\n';
   if(f==choose-1){if(m.Read8(0xff8483)!=expected||m.Read8(0xff8883)!=expected)throw std::runtime_error("Native hidden selection did not reach both requested forms");ppm(out/(std::to_string(expected)+"-select.ppm"),scene.picture().pixels.data());std::cout<<"GOLD_FORM expected="<<expected<<" selected="<<unsigned(m.Read8(0xff8483))<<","<<unsigned(m.Read8(0xff8883))<<" original_start_taps="<<taps<<std::endl;}
   if(f==choose+240){if(m.Read16(0xff8000)!=2||m.Read16(0xff8004)!=4||m.Read16(0xff8008)!=2)throw std::runtime_error("VS capture is not on the native VS screen");ppm(out/(std::to_string(expected)+"-vs.ppm"),scene.picture().pixels.data());ppm(out/(std::to_string(expected)+"-vs-original.ppm"),m.Picture(),m.PictureWidth());std::ofstream list(out/(std::to_string(expected)+"-vs-objects.txt"));for(auto[t,a,x,y]:vsInventory.objects)list<<std::hex<<t<<' '<<a<<std::dec<<' '<<x<<' '<<y<<'\n';}
   if(f==choose+900){if(m.Read8(0xff8483)!=expected||m.Read8(0xff8883)!=expected||m.Read16(0xff8000)!=2||m.Read16(0xff8004)!=4||m.Read16(0xff8008)!=4)throw std::runtime_error("Native hidden forms did not reach battle");ppm(out/(std::to_string(expected)+"-battle.ppm"),scene.picture().pixels.data());std::cout<<"GOLD_FORM_BATTLE expected="<<expected<<" chars="<<unsigned(m.Read8(0xff8483))<<","<<unsigned(m.Read8(0xff8883))<<" state="<<m.Read16(0xff8000)<<","<<m.Read16(0xff8004)<<","<<m.Read16(0xff8008)<<std::endl;}
  }
  if(g.machine().cpu.interpreted||g.machine().soundCpu.interpreted)throw std::runtime_error("Unexpected interpretation");
 }
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
