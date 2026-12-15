// Private cold-game camera/edge review using the maintained NativeGame path.
#include "../src/scene_composition.h"
#include "../src/wide_rules.h"
#include "../third_party/cps2recomp/runtime/native.h"
#include "../third_party/cps2recomp/runtime/native_z80.h"
#include <sodium.h>
#include <fstream>
#include <sstream>
#include <map>
#include <iostream>
#include <csignal>
#include "zero2alpha_store_trace.h"
#undef W8
#undef W16
#undef W32
static void picture(const std::filesystem::path&p,const uint32_t*data,int width){
 std::ofstream f(p,std::ios::binary);f<<"P6\n"<<width<<" 224\n255\n";for(int i=0;i<width*224;++i){auto c=data[i];char b[]={char(c),char(c>>8),char(c>>16)};f.write(b,3);}if(!f)throw std::runtime_error("Capture failed");
}
static bool(*savedOwnHook)(cps2recomp::M68K&,uint32_t)=nullptr;
static std::ofstream* hookTrace=nullptr;
static unsigned reviewField=0;
int main(int argc,char**argv)try{
 if(argc<4)return 2;if(sodium_init()<0)throw std::runtime_error("Sodium failed");
 const auto out=std::filesystem::path(argv[3]);std::filesystem::create_directories(out);
 bool original=false,motionAssist=false,debugWatch=false;unsigned prelude=0;int stage=-1;for(int i=4;i<argc;++i){std::string_view flag=argv[i];if(flag=="--original")original=true;else if(flag=="--motion-assist")motionAssist=true;else if(flag=="--debug-watch")debugWatch=true;else if(flag=="--prelude"&&i+1<argc)prelude=std::stoul(argv[++i],nullptr,0);else if(flag=="--stage"&&i+1<argc)stage=std::stoi(argv[++i]);else throw std::runtime_error("Unknown review flag");}
 auto assets=std::make_shared<alpha::Assets>(argv[1]);if(!assets->alpha2)throw std::runtime_error("Private runner requires Alpha2");
 alpha::NativeGame game(assets);game.wideGameplay(!original);auto&m=game.machine();
 if(!m.cpu.nativeCode||!m.cpu.nativeCode->entryCount||!m.soundCpu.nativeCode||!m.soundCpu.nativeCode->entryCount)throw std::runtime_error("No named native code");
 std::ofstream nativeHooks(out/"native-hooks.txt");
 if(stage==17){savedOwnHook=m.cpu.ownHook;hookTrace=&nativeHooks;m.cpu.ownHook=[](cps2recomp::M68K&c,uint32_t pc){if(pc==0x70100||pc==0xfa94||pc==0x3ba00)*hookTrace<<std::dec<<reviewField<<' '<<std::hex<<pc<<' '<<c.a[0]<<' '<<c.a[3]<<' '<<c.a[6]<<' '<<c.d[0]<<' '<<c.d[1]<<'\n';return savedOwnHook(c,pc);};}
 std::ofstream positionWrites(out/"position-writes.txt");auto previousWrite=m.resourceWrite;
 if(stage==17)m.resourceWrite=[&,previousWrite](uint32_t a,uint16_t value,uint16_t mask){if((reviewField==1400||reviewField==2200)&&((a>=0xff8410&&a<=0xff8413)||(a>=0xff8810&&a<=0xff8813)))positionWrites<<std::dec<<reviewField<<' '<<std::hex<<m.cpu.pc<<' '<<a<<' '<<value<<' '<<mask<<" old="<<m.Read16(a&~1u)<<'\n';return previousWrite&&previousWrite(a,value,mask);};
 alpha::WideScene scene;std::map<unsigned,rhk::net::Pads> script;std::ifstream input(argv[2]);if(!input)throw std::runtime_error("Missing original input script");std::string line;
 while(std::getline(input,line)){if(line.empty()||line[0]=='#')continue;std::istringstream r(line);unsigned n;uint64_t p1,p2;if(r>>n>>std::hex>>p1>>p2)script[n]={p1,p2};}
 rhk::net::Pads pads{};std::ofstream log(out/"trace.txt"),corners(out/"corners.txt");unsigned fighting=0;int left=10000,right=-10000,previousCamera=0,maxCameraStep=0;bool previousFight=false,recordedEdges[2]={};
 for(unsigned f=0;f<3200;++f){reviewField=f;if(auto i=script.find(f);i!=script.end())pads=i->second;
  if(debugWatch){zero2trace::field=f;if(f==1399)zero2trace::output=std::fopen((out/"direct-stores.txt").c_str(),"w");if(f==1403){std::fclose(zero2trace::output);zero2trace::output=nullptr;}}
  if(f>=1400){pads.p1=pads.p2=motionAssist?0u:f<2200?2u:1u;
   if(prelude&&f<1403)pads.p1=pads.p2=prelude;
   // Repeatable camera/renderer coverage through the retail collision and
   // camera routines. Stage choice, palettes and graphics use original UI.
   if(motionAssist){const int d=f<2200?-5:5;for(unsigned p=0;p<2;++p)m.Write16(0xff8412+p*0x400,int16_t(m.Read16(0xff8412+p*0x400))+d);}
  }
  const bool auditHud=!original&&f>=1400&&f%100==0;
  std::array<uint32_t,384*24> rasterHud{};
  auto inspect=[&](int y){
   if(y<200)return;auto&v=m.video;auto wide=v.wide;auto place=v.placeObject;auto panel=v.panelObject;auto marks=v.markObjects;auto mask=v.layerMask;
   v.wide={};v.layerMask=1;v.markObjects=true;v.panelObject=[](uint32_t t,uint16_t){return t>=0x6b600&&t<0x6bc70;};v.placeObject=[](uint32_t t,uint16_t,int&,int&){return t>=0x6b600&&t<0x6bc70;};
   v.RenderLine(y,rasterHud.data()+(y-200)*384);
   v.wide=wide;v.placeObject=place;v.panelObject=panel;v.markObjects=marks;v.layerMask=mask;
  };
  auto audio=scene.step(game,pads,auditHud?std::function<void(int)>(inspect):std::function<void(int)>{});(void)audio;

  const bool fight=m.Read16(0xff8000)==2&&m.Read16(0xff8004)==4&&m.Read16(0xff8008)==4;
  if(fight){if(stage>=0&&m.Read16(0xff8100)!=stage*2)throw std::runtime_error("Original selection loaded a different stage");++fighting;int camera=m.Read16(0xff82a2);left=std::min(left,camera);right=std::max(right,camera);if(previousFight)maxCameraStep=std::max(maxCameraStep,std::abs(camera-previousCamera));previousCamera=camera;}previousFight=fight;
  const auto ends=alpha::arena::ends(m.Read16(0xff8100)/2,true);
  if(fight&&f>=1400){
   const int camera=m.Read16(0xff82a2),targets[]={m.Read16(0xff82c4)+(original?0:ends.wing+ends.left),m.Read16(0xff82c6)-(original?0:ends.wing+ends.right)};
   for(int side=0;side<2;++side)if(!recordedEdges[side]&&camera==targets[side]){
    picture(out/(side?"right.ppm":"left.ppm"),original?m.Picture():scene.picture().pixels.data(),original?384:512);
    corners<<side<<' '<<f<<' '<<camera<<'\n';corners.flush();recordedEdges[side]=true;
   }
  }
  if(auditHud&&fight){
   unsigned checked[2]={};
   for(int y=200;y<224;++y)for(int x=0;x<384;++x)if(rasterHud[(y-200)*384+x]&0x40000000){
    const int target=x+64+(x<192?-ends.wing:ends.wing);const auto ink=scene.hudPixels()[y*512+target];
    const bool complete=ink&0x40000000;
    const auto wanted=rasterHud[(y-200)*384+x]&0xffffff;
    const bool exact=wanted==(scene.picture().pixels[y*512+target]&0xffffff);
    if(!complete||!exact){picture(out/("missing-ink-"+std::to_string(f)+".ppm"),scene.picture().pixels.data(),512);throw std::runtime_error("Independent live-raster meter mismatch at"+std::to_string(f)+":"+std::to_string(x)+","+std::to_string(y));}
    ++checked[x>=192];
   }
   if(!checked[0]||!checked[1])throw std::runtime_error("Incomplete Alpha2 native meter oracle");
   std::cout<<"ALPHA2_COMPLETE_METERS frame="<<f<<" left="<<checked[0]<<" right="<<checked[1]<<" all_ink_present=1 independent_raster_colors_exact=1\n";
  }
  if(stage==17&&f>=1400&&f%100==0)for(unsigned base=0xff8400;base<0xfffc00;base+=0x400){unsigned character=m.Read8(base+0x83);if(character==17||character==18)std::cout<<"GEN_SLOT frame="<<f<<" base="<<std::hex<<base<<" state4="<<(uint32_t(m.Read16(base+4))<<16|m.Read16(base+6))<<" inputs="<<(uint32_t(m.Read16(base+0x8c))<<16|m.Read16(base+0x8e))<<std::dec<<" char="<<character<<" ai="<<unsigned(m.Read8(base+0xa4))<<" frac="<<m.Read16(base+0x10)<<" x="<<m.Read16(base+0x12)<<" state="<<m.Read16(base)<<'\n';}
  if(f>=1400&&f%100==0)std::cout<<"ALPHA2_CONTROL frame="<<f<<" characters="<<unsigned(m.Read8(0xff8483))<<","<<unsigned(m.Read8(0xff8883))<<" human_ai="<<unsigned(m.Read8(0xff84a4))<<","<<unsigned(m.Read8(0xff88a4))<<" pads="<<pads.p1<<","<<pads.p2<<" x="<<m.Read16(0xff8412)<<","<<m.Read16(0xff8812)<<'\n';
  if(f%100==0||f==2100||f==3100){log<<f<<' '<<m.Read16(0xff8000)<<' '<<m.Read16(0xff8004)<<' '<<m.Read16(0xff8008)<<' '<<m.Read16(0xff800c)<<' '<<m.Read16(0xff8100)/2<<' '<<m.Read16(0xff82a2)<<' '<<m.Read16(0xff82c4)<<' '<<m.Read16(0xff82c6)<<' '<<scene.stageLines()<<'\n';log.flush();}
  if(f==1100||f==1400||f==1600||f==2100||f==2600||f==3100)picture(out/(std::to_string(f)+".ppm"),original?m.Picture():scene.picture().pixels.data(),original?384:512);
 }
 if(m.cpu.interpreted||m.soundCpu.interpreted)throw std::runtime_error("Interpreter used");
 std::cout<<"ALPHA2_REFERENCE_RULES fields=3200 fight_fields="<<fighting<<" camera="<<left<<".."<<right<<" max_camera_step="<<maxCameraStep<<" motion_assist="<<motionAssist<<" original="<<original<<" interpreted=0/0\n";
 if(!fighting)throw std::runtime_error("No battle in cold review");return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
