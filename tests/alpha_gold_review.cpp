// Private original-input capture for Alpha's own stage/viewport resources.
#include "../src/scene_composition.h"
#include "../src/widescreen_projection.h"
#include "../src/alpha_stage_view.h"
#include "../third_party/cps2recomp/fight/wide_ends.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <tuple>
static void ppm(const std::filesystem::path&p,const uint32_t*data,int width){std::ofstream f(p,std::ios::binary);f<<"P6\n"<<width<<" 224\n255\n";for(int n=0;n<width*224;++n){auto c=data[n];char b[]={char(c),char(c>>8),char(c>>16)};f.write(b,3);}if(!f)throw std::runtime_error("Alpha capture failed");}
int main(int argc,char**argv)try{
 if(argc<4||sodium_init()<0)return 2;auto assets=std::make_shared<alpha::Assets>(argv[1]);if(!assets->alpha1)throw std::runtime_error("Requires original Alpha");
 const auto out=std::filesystem::path(argv[3]);std::filesystem::create_directories(out);const unsigned fields=argc>4?std::stoul(argv[4]):3600;
 bool original=false,planes=false;int stage=-1,gauge=-1;for(int i=5;i<argc;++i){std::string_view a=argv[i];if(a=="--original")original=true;else if(a=="--planes")planes=true;else if(a=="--stage"&&i+1<argc)stage=std::stoi(argv[++i]);else if(a=="--gauge"&&i+1<argc)gauge=std::stoi(argv[++i]);else throw std::runtime_error("Unknown Alpha review option");}
 if(stage>12||gauge>144)throw std::runtime_error("Invalid private Alpha review assistance");
 alpha::NativeGame game(assets);game.wideGameplay(!original);alpha::WideScene scene;auto&m=game.machine();
 std::map<unsigned,rhk::net::Pads> inputs;std::ifstream input(argv[2]);std::string line;while(std::getline(input,line)){if(line.empty()||line[0]=='#')continue;std::istringstream r(line);unsigned f,p1,p2;if(r>>f>>std::hex>>p1>>p2)inputs[f]={p1,p2};}
 rhk::net::Pads pads{};std::ofstream trace(out/"trace.txt");
 for(unsigned f=0;f<fields;++f){if(auto it=inputs.find(f);it!=inputs.end())pads=it->second;if(f>=2200)pads.p1=pads.p2=f<2800?2:1;
  // Private gallery selection precedes the original battle graphics/palette
  // loader. It does not substitute any stage resources or move a player.
  // The original selector assigns the stage at field802. Its battle loader
  // begins at911; choose between those events, preserving both characters.
  if(stage>=0&&f>=820&&f<=910)m.Write16(0xffae00,stage*2);
  if(gauge>=0&&f>=2200){m.Write16(0xff84be,gauge);m.Write16(0xff88be,gauge);}
  scene.step(game,pads);
  trace<<f<<' '<<m.Read16(0xff8000)<<' '<<m.Read16(0xff8004)<<' '<<m.Read16(0xff8008)<<' '<<m.Read16(0xff800c)<<' '<<m.Read16(0xffae00)/2<<' '<<m.Read16(0xff82a2)<<' '<<m.Read16(0xff82c4)<<' '<<m.Read16(0xff82c6)<<' '<<scene.stageLines()<<'\n';
  if(!original&&scene.stageLines()==224&&f>=2000&&f%100==0){
   auto &v=m.video;auto wide=v.wide;auto place=v.placeObject;auto predicate=v.panelObject;auto marks=v.markObjects;auto layers=v.markLayers;auto mask=v.layerMask;
   v.wide={};v.markObjects=true;v.markLayers=2;v.layerMask=2;
   v.placeObject=[](uint32_t tile,uint16_t attr,int&,int&){return(attr&31)>=26&&!((attr&31)==31&&tile>=0x1b7a0&&tile<0x1b7b0);};
   v.panelObject=[](uint32_t,uint16_t){return true;};std::vector<uint32_t> expected(384*224,0);unsigned count[2]={};
   for(int y=200;y<224;++y){v.RenderLine(y,expected.data()+384*y);for(int x=0;x<384;++x)if(expected[y*384+x]&0x40000000){int target=x+(x<192?0:128);if((expected[y*384+x]&0xffffff)!=(scene.picture().pixels[y*512+target]&0xffffff))throw std::runtime_error("Complete Alpha meter ink missing under shadow at field"+std::to_string(f)+" x"+std::to_string(x));++count[x>=192];}}
   if(!count[0]||!count[1])throw std::runtime_error("No complete meter oracle");
   if(f==2600||f==3400){std::ofstream raw(out/(std::to_string(f)+"-hud-ink.pixels"),std::ios::binary);raw.write(reinterpret_cast<char*>(expected.data()),expected.size()*4);}
   v.wide=wide;v.placeObject=place;v.panelObject=predicate;v.markObjects=marks;v.markLayers=layers;v.layerMask=mask;
   std::cout<<"ALPHA_COMPLETE_METER frame="<<f<<" left="<<count[0]<<" right="<<count[1]<<" exact=1\n";
  }
  if(stage<0?f%100==0:(f==2100||f==2600||f==3400))ppm(out/(std::to_string(f)+".ppm"),original?m.Picture():scene.picture().pixels.data(),original?384:512);
  if(planes&&(f==2600||f==3400)){
   auto savedWide=m.video.wide;auto savedMask=m.video.layerMask;auto savedMarks=m.video.markLayers;auto savedObjects=m.video.markObjects;auto savedPredicate=m.video.panelObject;
   const int cam=m.Read16(0xff82a2),lo=m.Read16(0xff82c4),hi=m.Read16(0xff82c6);const auto view=alpha::stage_view::alphaView(stage,cam,lo,hi);int shift=view.background,far=view.far;
   std::ofstream data(out/(std::to_string(f)+".maps"),std::ios::binary);int meta[]={cam,lo,hi,stage,shift,far};data.write(reinterpret_cast<char*>(meta),sizeof(meta));data.write(reinterpret_cast<char*>(m.cpsA),sizeof(m.cpsA));data.write(reinterpret_cast<char*>(m.videoRam.data()),m.videoRam.size());
   // Retain128 native pixels beyond each side of the actual512-column
   // image. This is a graphics-only diagnostic for finite-plane bounds.
   m.video.wide={};m.video.wide.side=192;m.video.wide.scroll[1]=shift;m.video.wide.scroll[2]=far;m.video.markObjects=true;m.video.panelObject=[](uint32_t,uint16_t){return false;};
   std::vector<uint32_t> layer(768*224);for(int p:{1,2}){m.video.layerMask=m.video.markLayers=1u<<(p+1);for(int y=0;y<224;++y)m.video.RenderLine(y,layer.data()+768*y);const auto name=std::to_string(f)+"-plane"+std::to_string(p);ppm(out/(name+".ppm"),layer.data(),768);std::ofstream pixels(out/(name+".pixels"),std::ios::binary);pixels.write(reinterpret_cast<const char*>(layer.data()),layer.size()*4);}
   m.video.wide=savedWide;m.video.layerMask=savedMask;m.video.markLayers=savedMarks;m.video.markObjects=savedObjects;m.video.panelObject=savedPredicate;
  }
 }
 if(stage>=0&&m.Read16(0xffae00)!=stage*2)throw std::runtime_error("Original stage selection changed");
 if(gauge>=0&&!original){
  auto wide=m.video.wide;auto place=m.video.placeObject;auto predicate=m.video.panelObject;auto marks=m.video.markObjects;auto layers=m.video.markLayers;
  m.video.wide={};m.video.placeObject={};m.video.panelObject=[](uint32_t tile,uint16_t attr){return(attr&31)>=26&&!((attr&31)==31&&tile>=0x1b7a0&&tile<0x1b7b0);};m.video.markObjects=true;m.video.markLayers=2;
  std::array<uint32_t,384*224> hud;auto mask=m.video.layerMask;
  for(int y=0;y<224;++y){
   m.video.layerMask=y>=200?2u:mask;
   m.video.placeObject=y>=200?std::function<bool(uint32_t,uint16_t,int&,int&)>([](uint32_t tile,uint16_t attr,int&,int&){return(attr&31)>=26&&!((attr&31)==31&&tile>=0x1b7a0&&tile<0x1b7b0);}):decltype(m.video.placeObject){};
   m.video.RenderLine(y,hud.data()+384*y);
  }
  m.video.layerMask=mask;m.video.wide=wide;m.video.placeObject=place;m.video.panelObject=predicate;m.video.markObjects=marks;m.video.markLayers=layers;
  unsigned top=0,left=0,right=0;for(int y=0;y<224;++y)for(int x=0;x<384;++x)if(hud[y*384+x]&0x40000000){const int dest=x+(y<200?64:x<192?0:128);if((hud[y*384+x]&0xffffff)!=(scene.picture().pixels[y*512+dest]&0xffffff))throw std::runtime_error("Alpha native HUD pixel mismatch at"+std::to_string(x)+","+std::to_string(y));if(y<200)++top;else if(x<192)++left;else++right;}
  if(!top||!left||!right)throw std::runtime_error("Incomplete Alpha meter check");std::cout<<"ALPHA_METERS gauge="<<gauge<<" top="<<top<<" left="<<left<<" right="<<right<<" exact=1\n";
  ppm(out/"meter-original.ppm",hud.data(),384);ppm(out/"meter-wide.ppm",scene.picture().pixels.data(),512);
 }
 std::set<std::tuple<unsigned,unsigned,int,int>> objects;m.video.placeObject=[&](uint32_t tile,uint16_t attr,int&x,int&y){int px=((x+((attr&128)?m.objectRegs[4]:0)+64-m.objectRegs[4])&1023)-64,py=((y+((attr&128)?m.objectRegs[5]:0)+16-m.objectRegs[5])&1023)-16;objects.emplace(tile,attr,px,py);return true;};std::array<uint32_t,384> row;for(unsigned y=0;y<224;++y)m.video.RenderLine(y,row.data());m.video.placeObject={};
 std::ofstream list(out/"objects.txt");for(auto [tile,attr,x,y]:objects)list<<std::hex<<tile<<' '<<attr<<std::dec<<' '<<x<<' '<<y<<'\n';
 if(m.cpu.interpreted||m.soundCpu.interpreted)throw std::runtime_error("Interpreter used");std::cout<<"ALPHA_GOLD_REVIEW fields="<<fields<<" original="<<original<<" interpreted=0/0\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
