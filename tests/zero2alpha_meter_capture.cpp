// Private native HUD evidence. Gauge assistance is not part of a player build.
#include "../src/scene_composition.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
static bool hud(uint32_t tile,uint16_t){return tile>=0x6b600&&tile<0x6bc70;}
static void ppm(const std::filesystem::path&p,const uint32_t*data,int width){
 std::ofstream f(p,std::ios::binary);f<<"P6\n"<<width<<" 224\n255\n";
 for(int n=0;n<width*224;++n){auto c=data[n];char b[]={char(c),char(c>>8),char(c>>16)};f.write(b,3);}if(!f)throw std::runtime_error("Meter capture failed");
}
int main(int argc,char**argv)try{
 if(argc!=4||sodium_init()<0)return 2;auto assets=std::make_shared<alpha::Assets>(argv[1]);if(!assets->zero2alpha)throw std::runtime_error("Requires Zero2Alpha");
 alpha::NativeGame game(assets);game.wideGameplay(true);auto&m=game.machine();alpha::WideScene scene;
 std::filesystem::path out=argv[3];std::filesystem::create_directories(out);
 std::map<unsigned,rhk::net::Pads> inputs;std::ifstream script(argv[2]);std::string line;
 while(std::getline(script,line)){if(line.empty()||line[0]=='#')continue;std::istringstream r(line);unsigned n,p1,p2;if(r>>n>>std::hex>>p1>>p2)inputs[n]={p1,p2};}
 rhk::net::Pads pads{};for(unsigned n=0;n<1500;++n){if(auto it=inputs.find(n);it!=inputs.end())pads=it->second;scene.step(game,pads);}
 if(m.Read16(0xff8000)!=2||m.Read16(0xff8004)!=4||m.Read16(0xff8008)!=4)throw std::runtime_error("No battle");
 auto state=game.save();unsigned cases=0,pixels=0;
 for(unsigned gauge:{0u,0x18u,0x30u,0x60u,0x90u}){
  game.load(state);
  auto &m=game.machine(); // transactional load replaces the board instance
  for(unsigned n=0;n<5;++n){m.Write16(0xff849e,gauge);m.Write16(0xff889e,gauge);scene.step(game,{});}
  ppm(out/(std::to_string(gauge)+"-wide.ppm"),scene.picture().pixels.data(),512);
  // Independently render the original384-pixel native HUD, then check the
  // complete actual output, including filled bars and LEVEL/MAXIMUM glyphs.
  auto wide=m.video.wide;auto place=m.video.placeObject;auto panel=m.video.panelObject;bool marks=m.video.markObjects;
  m.video.wide={};m.video.placeObject={};m.video.panelObject=hud;m.video.markObjects=true;
  std::array<uint32_t,384*224> original;
  auto mask=m.video.layerMask;
  for(unsigned y=0;y<224;++y){
   m.video.layerMask=y>=200?1u:mask;
   m.video.placeObject=y>=200?std::function<bool(uint32_t,uint16_t,int&,int&)>([](uint32_t t,uint16_t a,int&,int&){return hud(t,a);}):decltype(m.video.placeObject){};
   m.video.RenderLine(y,original.data()+384*y);
  }
  m.video.layerMask=mask;
  m.video.wide=wide;m.video.placeObject=place;m.video.panelObject=panel;m.video.markObjects=marks;
  ppm(out/(std::to_string(gauge)+"-original.ppm"),original.data(),384);
  unsigned left=0,right=0,top=0;
  for(unsigned y=0;y<224;++y)for(unsigned x=0;x<384;++x)if(original[y*384+x]&0x40000000){
   const int offset=y<200?64:x<192?0:128;
   auto wanted=original[y*384+x]&0xffffff,actual=scene.picture().pixels[y*512+x+offset]&0xffffff;
   if(wanted!=actual)throw std::runtime_error("Native HUD pixel changed or missing at gauge="+std::to_string(gauge)+" x="+std::to_string(x)+" y="+std::to_string(y));
   if(y<200)++top;else if(x<192)++left;else++right;
  }
  if(!left||!right||!top)throw std::runtime_error("Incomplete native HUD evidence");
  pixels+=left+right;std::cout<<"GAUGE "<<gauge<<" left="<<left<<" right="<<right<<" top="<<top<<" exact_native_pixels=1\n";++cases;
 }
 if(game.machine().cpu.interpreted||game.machine().soundCpu.interpreted)throw std::runtime_error("Interpreter used");
 std::cout<<"ZERO2ALPHA_METERS cases="<<cases<<" exact_meter_pixels="<<pixels<<" main_and_sound_interpreted=0 private_gauge_assist=1\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
