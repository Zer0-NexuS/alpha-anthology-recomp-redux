// Private original-input/raster-time evidence, never a Windows player.
#include "../src/scene_composition.h"
#include <algorithm>
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <tuple>

static void ppm(const std::filesystem::path& path,const uint32_t* pixels,int width){
 std::ofstream out(path,std::ios::binary);out<<"P6\n"<<width<<" 224\n255\n";
 for(int n=0;n<width*224;++n){uint32_t c=pixels[n];const char b[]{char(c),char(c>>8),char(c>>16)};out.write(b,3);}
 if(!out)throw std::runtime_error("Private Alpha screen capture failed");
}
int main(int argc,char**argv)try{
 if(argc<5||sodium_init()<0)return 2;
 auto assets=std::make_shared<alpha::Assets>(argv[1]);if(!assets->alpha1)throw std::runtime_error("Requires Anthology Alpha");
 const auto folder=std::filesystem::path(argv[2]);std::filesystem::create_directories(folder);
 const unsigned fields=std::stoul(argv[3]);const bool original=argc>5&&std::string_view(argv[5])=="--original";
 std::map<unsigned,rhk::net::Pads> events;std::ifstream input(argv[4]);std::string line;
 while(std::getline(input,line)){if(line.empty()||line[0]=='#')continue;std::istringstream in(line);unsigned f,a,b;if(in>>f>>std::hex>>a>>b)events[f]={a,b};}
 alpha::NativeGame game(assets);game.wideGameplay(!original);alpha::WideScene scene;auto& m=game.machine();rhk::net::Pads pads{};
 std::ofstream trace(folder/"trace.txt");
 std::vector<uint32_t> native(512*224),source(384*224);
 std::array<uint16_t,3> zero;for(unsigned n=0;n<3;++n)zero[n]=game.resourceMap().PlaneCodeForRender(n,0);
 const auto blank=assets->transparentTiles;
 for(unsigned f=0;f<fields;++f){
  if(auto it=events.find(f);it!=events.end())pads=it->second;
  const bool keep=f%60==0;
  std::set<std::tuple<uint32_t,uint16_t,int,int>> objects;
  auto audio=scene.step(game,pads,[&](int row){if(!keep)return;
   std::copy_n(m.Picture()+row*m.PictureWidth(),384,source.data()+row*384);
   auto& v=m.video;auto wide=v.wide;auto tile=v.tileOverride;auto place=v.placeObject;const bool keepsY=v.placeObjectKeepsY;
   v.wide={};v.wide.side=64;
   v.tileOverride=[=](int plane,int,int,int x,uint16_t& code,uint16_t& attr){if((x+(8<<plane)<=64||x>=448)&&!attr&&code==zero[plane]){code=blank[plane];return true;}return false;};
   v.placeObjectKeepsY=true;
   v.placeObject=[&](uint32_t tile,uint16_t attr,int& x,int& y){
    int px=((x+((attr&128)?m.objectRegs[4]:0)+64-m.objectRegs[4])&1023)-64,py=((y+((attr&128)?m.objectRegs[5]:0)+16-m.objectRegs[5])&1023)-16;objects.emplace(tile,attr,px,py);return true;};
   v.RenderLine(row,native.data()+row*512);v.wide=wide;v.tileOverride=tile;v.placeObject=place;v.placeObjectKeepsY=keepsY;
  });
  uint64_t hash=14695981039346656037ull;auto add=[&](const void* p,size_t n){for(auto b=static_cast<const unsigned char*>(p);n--;){hash=(hash^*b++)*1099511628211ull;}};
  add(m.ram.data(),m.ram.size());add(m.videoRam.data(),m.videoRam.size());add(audio.audio.data(),audio.audio.size()*sizeof(audio.audio[0]));
  trace<<f<<' '<<m.Read16(0xff8000)<<' '<<m.Read16(0xff8004)<<' '<<m.Read16(0xff8008)<<' '<<m.Read16(0xff800c)<<' '<<scene.stageLines()<<' '<<scene.menuLines()<<' '<<std::hex<<hash<<std::dec<<'\n';
  if(keep){
   ppm(folder/(std::to_string(f)+"-wide.ppm"),scene.picture().pixels.data(),512);
   ppm(folder/(std::to_string(f)+"-original.ppm"),source.data(),384);
   ppm(folder/(std::to_string(f)+"-native.ppm"),native.data(),512);
   std::ofstream list(folder/(std::to_string(f)+"-objects.txt"));for(auto [tile,attr,x,y]:objects)list<<std::hex<<tile<<' '<<attr<<std::dec<<' '<<x<<' '<<y<<'\n';
  }
 }
 if(m.cpu.interpreted||m.soundCpu.interpreted)throw std::runtime_error("Unexpected interpreted instructions");
 std::cout<<"ALPHA_NONBATTLE fields="<<fields<<" original="<<original<<" interpreted=0/0\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
