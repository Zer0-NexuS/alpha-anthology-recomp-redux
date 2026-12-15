// Observe the original 4:3 game's actual per-raster fighter/HUD priority.
#include "../src/native_game.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <sstream>
#include <map>
int main(int argc,char**argv)try{
 if(argc!=3||sodium_init()<0)return 2;
 auto assets=std::make_shared<alpha::Assets>(argv[1]);alpha::NativeGame game(assets);game.wideGameplay(false);auto&m=game.machine();
 std::map<unsigned,rhk::net::Pads> inputs;std::ifstream file(argv[2]);if(!file)throw std::runtime_error("Missing inputs");std::string line;
 while(std::getline(file,line)){std::istringstream r(line);unsigned f,a,b;if(r>>f>>std::hex>>a>>b)inputs[f]={a,b};}
 uint64_t upper=0,lower=0,upperFighter=0,lowerFighter=0;unsigned captures=0;unsigned frame=0;
 auto isHud=[](uint32_t tile,uint16_t attr){return(attr&31)>=26&&!((attr&31)==31&&tile>=0x1b7a0&&tile<0x1b7b0);};
 m.pictureLine=[&](int y){
  if(m.Read16(0xff8000)!=2||m.Read16(0xff8004)!=4||m.Read16(0xff8008)!=4||!(y<80||y>=200))return;
  auto&v=m.video;auto mask=v.layerMask;auto marks=v.markObjects;auto layers=v.markLayers;auto place=v.placeObject;auto panel=v.panelObject;
  std::array<uint32_t,384> full,hud,noFighter;v.RenderLine(y,full.data());
  v.layerMask=2;v.markObjects=true;v.markLayers=2;v.panelObject=[](uint32_t,uint16_t){return true;};v.placeObject=[&](uint32_t t,uint16_t a,int&,int&){return isHud(t,a);};v.RenderLine(y,hud.data());
  v.layerMask=mask;v.markObjects=false;v.markLayers=layers;v.panelObject=panel;v.placeObject=[&](uint32_t t,uint16_t a,int&,int&){return isHud(t,a)||(a&31)==24||(a&31)==25;};v.RenderLine(y,noFighter.data());
  for(int x=0;x<384;++x)if(hud[x]&0x40000000){const bool different=(hud[x]&0xffffff)!=(full[x]&0xffffff);if(different){(y<80?upper:lower)++;if((hud[x]&0xffffff)==(noFighter[x]&0xffffff))(y<80?upperFighter:lowerFighter)++;}}
  v.layerMask=mask;v.markObjects=marks;v.markLayers=layers;v.placeObject=place;v.panelObject=panel;
 };
 rhk::net::Pads pads{};for(frame=0;frame<3600;++frame){if(auto it=inputs.find(frame);it!=inputs.end())pads=it->second;game.step(pads);}
 m.pictureLine={};std::cout<<"ORIGINAL_ALPHA_HUD_PRIORITY fields=3600 upper_hidden="<<upper<<" upper_hidden_by_fighters="<<upperFighter<<" lower_hidden="<<lower<<" lower_hidden_by_fighters_or_shadows="<<lowerFighter<<" interpreted="<<m.cpu.interpreted<<'/'<<m.soundCpu.interpreted<<'\n';
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
