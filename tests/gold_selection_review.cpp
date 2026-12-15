// Private cold original-controller selection coverage. Drawing is deferred
// until the stable selection field; no game RAM writes or CPU-state resume.
#include "../src/scene_composition.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <limits>
static void ppm(const std::filesystem::path&p,const uint32_t*b){std::ofstream o(p,std::ios::binary);o<<"P6\n512 224\n255\n";for(unsigned i=0;i<512*224;++i){char c[]={char(b[i]),char(b[i]>>8),char(b[i]>>16)};o.write(c,3);}}
int main(int argc,char**argv)try{
 if(argc!=4||sodium_init()<0)return 2;auto assets=std::make_shared<alpha::Assets>(argv[1]);if(!assets->gold)throw std::runtime_error("Requires Gold");
 std::filesystem::path scripts(argv[2]),out(argv[3]);std::filesystem::create_directories(out);uint64_t pixels=0;unsigned fields=0;bool failed=false;
 std::ofstream report(out/"selection.txt");
 for(unsigned hero=0;hero<18;++hero){std::map<unsigned,rhk::net::Pads>events;std::ifstream input(scripts/(std::to_string(hero)+".txt"));if(!input)throw std::runtime_error("Missing original script");std::string line;unsigned confirm=~0u;
  while(std::getline(input,line)){std::istringstream s(line);unsigned f,a,b;if(s>>f>>std::hex>>a>>b){events[f]={a,b};if(f>=560&&(a&0x10)&&(b&0x10))confirm=std::min(confirm,f);}}
  if(confirm==~0u)throw std::runtime_error("Missing original confirmation");
  alpha::NativeGame g(assets);g.wideGameplay(true);g.machine().drawing=false;rhk::net::Pads pads{};
  for(unsigned f=0;f<confirm-1;++f){if(auto i=events.find(f);i!=events.end())pads=i->second;g.step(pads);}
  g.machine().drawing=true;alpha::WideScene scene;std::vector<uint32_t>expected(512*64),actors(512*224);uint32_t minTile=~0u,maxTile=0;auto&m=g.machine();
  m.video.markObjects=true;m.video.markLayers=0;
  m.video.panelObject=[](uint32_t t,uint16_t a){unsigned p=a&31;return !(t>=0x69000&&p>=2&&p<=7);};
  scene.step(g,pads,[&](int y){auto&v=m.video;auto wide=v.wide;auto mask=v.layerMask;auto place=v.placeObject;auto objects=v.markObjects;auto layers=v.markLayers;auto pred=v.panelObject;auto keeps=v.placeObjectKeepsY;
   v.wide={};v.layerMask=1;v.markObjects=true;v.markLayers=0;v.panelObject=[](uint32_t,uint16_t){return true;};v.placeObjectKeepsY=true;
   v.placeObject=[&](uint32_t t,uint16_t a,int&,int&){unsigned p=a&31;bool yes=t>=0x69000&&p>=2&&p<=7;if(yes){minTile=std::min(minTile,t);maxTile=std::max(maxTile,t);}return yes;};std::array<uint32_t,384>row;v.RenderLine(y,row.data());
   if(y<64)for(unsigned x=0;x<384;++x)if(row[x]&0x40000000u){const unsigned pal=(row[x]>>24)&31,d=x+(pal<=4?0:128);if(d<512)expected[y*512+d]=row[x];}
   v.placeObject=[](uint32_t t,uint16_t a,int&,int&){unsigned p=a&31;return t<0x17030&&(t<0x16a60||t>=0x16a70)&&p<=1;};v.RenderLine(y,row.data());
   for(unsigned x=0;x<384;++x)if(row[x]&0x40000000u){const unsigned pal=(row[x]>>24)&31,d=x+(pal==0?0:128);if(d<512)actors[y*512+d]=row[x];}
   v.wide=wide;v.layerMask=mask;v.placeObject=place;v.markObjects=objects;v.markLayers=layers;v.panelObject=pred;v.placeObjectKeepsY=keeps;
  });
  if(m.Read16(0xff8000)!=2||m.Read16(0xff8004)!=2||m.Read8(0xff8483)!=hero||m.Read8(0xff8883)!=hero)throw std::runtime_error("Original navigation did not reach requested selection");
  unsigned ink[2]={},different=0,occluded=0,actorInk[2]={};
  for(unsigned i=0;i<expected.size();++i)if((expected[i]&0x40000000u)&&!(scene.picture().pixels[i]&0x40000000u)){unsigned side=((expected[i]>>24)&31)<=4?0:1;++ink[side];if((expected[i]&0xffffffu)!=(scene.picture().pixels[i]&0xffffffu)){if(different<3)std::cerr<<"PORTRAIT_DIFF hero="<<hero<<" x="<<i%512<<" y="<<i/512<<'\n';++different;}}
  for(unsigned i=0;i<actors.size();++i)if((actors[i]&0x40000000u)&&!((scene.picture().pixels[i]&0x80000000u)&&((scene.picture().pixels[i]>>24)&31)==27)){const unsigned side=((actors[i]>>24)&31)==0?0:1;++actorInk[side];if((actors[i]&0xffffffu)!=(scene.picture().pixels[i]&0xffffffu)){if(different<3)std::cerr<<"ACTOR_DIFF hero="<<hero<<" x="<<i%512<<" y="<<i/512<<'\n';++different;}}
  ppm(out/(std::to_string(hero)+".ppm"),scene.picture().pixels.data());std::cout<<"ORIGINAL_PORTRAIT hero="<<hero<<" min="<<std::hex<<minTile<<" max="<<maxTile<<std::dec<<'\n';
  if(ink[0]<256||ink[1]<256||actorInk[0]<128||actorInk[1]<128||different){failed=true;std::cerr<<"SELECTION_FAILED hero="<<hero<<" differences="<<different<<'\n';}
  if(m.cpu.interpreted||m.soundCpu.interpreted)throw std::runtime_error("Unexpected interpreted instructions");
  ppm(out/(std::to_string(hero)+".ppm"),scene.picture().pixels.data());report<<hero<<' '<<confirm-1<<' '<<ink[0]<<' '<<ink[1]<<' '<<actorInk[0]<<' '<<actorInk[1]<<' '<<different<<'\n';pixels+=ink[0]+ink[1]+actorInk[0]+actorInk[1];fields+=confirm;
 }
 if(failed)throw std::runtime_error("One or more native selection images failed");
 std::cout<<"GOLD_SELECTION original_routes=18 players=2 fields="<<fields<<" native_portrait_pixels="<<pixels<<" differences=0 interpreted=0/0 resumed=false RAM_assist=false drawing_deferred_until_selection=true\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
