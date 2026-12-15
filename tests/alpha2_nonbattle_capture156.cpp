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
 if(!out)throw std::runtime_error("Private Gold screen capture failed");
}
int main(int argc,char**argv)try{
 if(argc<5||sodium_init()<0)return 2;
 auto assets=std::make_shared<alpha::Assets>(argv[1]);if(!assets->alpha2)throw std::runtime_error("Requires Alpha 2");
 const auto folder=std::filesystem::path(argv[2]);std::filesystem::create_directories(folder);
 const unsigned fields=std::stoul(argv[3]);bool original=false,transitions=false,inventory=false,inventoryOnly=false;
 for(int i=5;i<argc;++i){std::string_view flag(argv[i]);if(flag=="--original")original=true;else if(flag=="--transitions")transitions=true;else if(flag=="--inventory")inventory=true;else if(flag=="--inventory-only")inventory=inventoryOnly=true;else throw std::runtime_error("Unknown private capture option");}
 std::map<unsigned,rhk::net::Pads> events;std::ifstream input(argv[4]);std::string line;
 while(std::getline(input,line)){if(line.empty()||line[0]=='#')continue;std::istringstream in(line);unsigned f,a,b;if(in>>f>>std::hex>>a>>b)events[f]={a,b};}
 alpha::NativeGame game(assets);game.wideGameplay(!original);alpha::WideScene scene;auto& m=game.machine();rhk::net::Pads pads{};
 std::ofstream trace(folder/"trace.txt");
 std::vector<uint32_t> native(512*224),source(384*224);
 std::array<uint16_t,3> zero;for(unsigned n=0;n<3;++n)zero[n]=game.resourceMap().PlaneCodeForRender(n,0);
 const auto blank=assets->transparentTiles;
 std::array<uint16_t,4>previousState{0xffff,0xffff,0xffff,0xffff};
 for(unsigned f=0;f<fields;++f){
  if(auto it=events.find(f);it!=events.end())pads=it->second;
  const std::array<uint16_t,4>preState{m.Read16(0xff8000),m.Read16(0xff8004),m.Read16(0xff8008),m.Read16(0xff800c)};
  const bool keep=inventoryOnly?std::set<unsigned>{420,500,560,599,620,680,720,840,960,1200,1380,1440,1500,1560,1680,1920,2400,2640,3000,3300}.contains(f):f%60==0||(transitions&&preState!=previousState);previousState=preState;
  const bool inspect=inventory&&(f==960||f==1200||f==1440||f==1680||f==2400||f==2640||f==3120||f==3240||f==3300);
  std::array<std::vector<uint32_t>,3> layers; if(inspect)for(auto &p:layers)p.resize(512*224);
  std::set<std::tuple<uint32_t,uint16_t,int,int>> objects;
  auto audio=scene.step(game,pads,[&](int row){
   std::copy_n(m.Picture()+row*m.PictureWidth(),384,source.data()+row*384);
   if(!keep||!inventory)return;
   auto& v=m.video;auto wide=v.wide;auto tile=v.tileOverride;auto place=v.placeObject;const bool keepsY=v.placeObjectKeepsY;
   v.wide={};v.wide.side=64;
   v.tileOverride=[=](int plane,int,int,int x,uint16_t& code,uint16_t& attr){if((x+(8<<plane)<=64||x>=448)&&!attr&&code==zero[plane]){code=blank[plane];return true;}return false;};
   v.placeObjectKeepsY=true;
   v.placeObject=[&](uint32_t tile,uint16_t attr,int& x,int& y){
    int px=((x+((attr&128)?m.objectRegs[4]:0)+64-m.objectRegs[4])&1023)-64,py=((y+((attr&128)?m.objectRegs[5]:0)+16-m.objectRegs[5])&1023)-16;objects.emplace(tile,attr,px,py);return true;};
   v.RenderLine(row,native.data()+row*512);
   if(inspect){auto mask=v.layerMask;for(unsigned p=0;p<3;++p){v.layerMask=2u<<p;v.RenderLine(row,layers[p].data()+row*512);}v.layerMask=mask;}
   v.wide=wide;v.tileOverride=tile;v.placeObject=place;v.placeObjectKeepsY=keepsY;
  });
  uint64_t hash=14695981039346656037ull;auto add=[&](const void* p,size_t n){for(auto b=static_cast<const unsigned char*>(p);n--;){hash=(hash^*b++)*1099511628211ull;}};
  add(m.ram.data(),m.ram.size());add(m.videoRam.data(),m.videoRam.size());add(audio.audio.data(),audio.audio.size()*sizeof(audio.audio[0]));
  trace<<f<<' '<<m.Read16(0xff8000)<<' '<<m.Read16(0xff8004)<<' '<<m.Read16(0xff8008)<<' '<<m.Read16(0xff800c)<<' '<<scene.stageLines()<<' '<<scene.menuLines()<<' '<<std::hex<<hash<<std::dec<<'\n';
  if(inventory&&!inventoryOnly&&(f==420||f==1200||f==1380||f==1440||f==1500||f==1560)){
   auto bytes=game.save();std::ofstream snapshot(folder/(std::to_string(f)+".state"),std::ios::binary);snapshot.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
   std::ofstream regs(folder/(std::to_string(f)+"-registers.txt"));for(unsigned i=0;i<32;++i)regs<<i<<' '<<std::hex<<m.cpsA[i]<<std::dec<<'\n';
   std::ofstream maps(folder/(std::to_string(f)+"-maps.bin"),std::ios::binary);maps.write(reinterpret_cast<const char*>(m.videoRam.data()),m.videoRam.size());
  }
  if(inventory&&keep&&f==1200){
   std::ofstream maps(folder/"fire-map.txt");maps<<"CPSA";for(auto a:m.cpsA)maps<<' '<<std::hex<<a;maps<<'\n';
   const unsigned base=(unsigned(m.cpsA[2])*256)&~0x3fffu&0x3ffffu;
   maps<<"zero="<<std::hex<<zero[1]<<" blank="<<blank[1]<<'\n';
   for(unsigned y:{0u,10u,15u,20u})for(unsigned c=0;c<64;++c){unsigned i=(y&15)+(c<<4)+((y&48)<<6);const auto*q=m.videoRam.data()+base+i*4;maps<<std::dec<<y<<' '<<c<<' '<<std::hex<<((q[0]<<8)|q[1])<<' '<<((q[2]<<8)|q[3])<<'\n';}
  }
  const std::array<uint16_t,4>postState{m.Read16(0xff8000),m.Read16(0xff8004),m.Read16(0xff8008),m.Read16(0xff800c)};
  if(keep||(transitions&&postState!=preState)){
   ppm(folder/(std::to_string(f)+"-wide.ppm"),scene.picture().pixels.data(),512);
   ppm(folder/(std::to_string(f)+"-original.ppm"),source.data(),384);
   if(inventory)ppm(folder/(std::to_string(f)+"-native.ppm"),native.data(),512);
   if(inspect)for(unsigned p=0;p<3;++p)ppm(folder/(std::to_string(f)+"-plane"+std::to_string(p)+".ppm"),layers[p].data(),512);
   if(inventory){std::ofstream list(folder/(std::to_string(f)+"-objects.txt"));for(auto [tile,attr,x,y]:objects)list<<std::hex<<tile<<' '<<attr<<std::dec<<' '<<x<<' '<<y<<'\n';}
  }
 }
 if(m.cpu.interpreted||m.soundCpu.interpreted)throw std::runtime_error("Unexpected interpreted instructions");
 std::cout<<"ALPHA2_NONBATTLE fields="<<fields<<" original="<<original<<" interpreted=0/0\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
