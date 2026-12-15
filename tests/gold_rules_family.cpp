// Private cold-game camera/edge review using the maintained NativeGame path.
#include "../src/scene_composition.h"
#include "../third_party/cps2recomp/runtime/native.h"
#include "../third_party/cps2recomp/runtime/native_z80.h"
#include <sodium.h>
#include <fstream>
#include <sstream>
#include <map>
#include <iostream>
static void picture(const std::filesystem::path&p,const uint32_t*data,int width){
 std::ofstream f(p,std::ios::binary);f<<"P6\n"<<width<<" 224\n255\n";for(int i=0;i<width*224;++i){auto c=data[i];char b[]={char(c),char(c>>8),char(c>>16)};f.write(b,3);}if(!f)throw std::runtime_error("Capture failed");
}
int main(int argc,char**argv)try{
 if(argc<4)return 2;if(sodium_init()<0)throw std::runtime_error("Sodium failed");
 const auto out=std::filesystem::path(argv[3]);std::filesystem::create_directories(out);
 bool original=false,motionAssist=false;int stage=-1;for(int i=4;i<argc;++i){std::string_view flag=argv[i];if(flag=="--original")original=true;else if(flag=="--motion-assist")motionAssist=true;else if(flag=="--stage"&&i+1<argc)stage=std::stoi(argv[++i]);else throw std::runtime_error("Unknown review flag");}
 auto assets=std::make_shared<alpha::Assets>(argv[1]);if(!assets->alpha2)throw std::runtime_error("Private runner requires Alpha2");
 alpha::NativeGame game(assets);game.wideGameplay(!original);auto&m=game.machine();
 if(!m.cpu.nativeCode||!m.cpu.nativeCode->entryCount||!m.soundCpu.nativeCode||!m.soundCpu.nativeCode->entryCount)throw std::runtime_error("No named native code");
 alpha::WideScene scene;std::map<unsigned,rhk::net::Pads> script;std::ifstream input(argv[2]);std::string line;
 while(std::getline(input,line)){if(line.empty()||line[0]=='#')continue;std::istringstream r(line);unsigned n;uint64_t p1,p2;if(r>>n>>std::hex>>p1>>p2)script[n]={p1,p2};}
 rhk::net::Pads pads{};std::ofstream log(out/"trace.txt");unsigned fighting=0;int left=10000,right=-10000,previousCamera=0,maxCameraStep=0;bool previousFight=false;
 for(unsigned f=0;f<3200;++f){if(auto i=script.find(f);i!=script.end())pads=i->second;
  if(f>=1400){pads.p1=pads.p2=motionAssist?0u:f<2200?2u:1u;
   // Repeatable camera/renderer coverage through the retail collision and
   // camera routines. Stage choice, palettes and graphics use original UI.
   if(motionAssist){const int d=f<2200?-5:5;for(unsigned p=0;p<2;++p)m.Write16(0xff8412+p*0x400,int16_t(m.Read16(0xff8412+p*0x400))+d);}
  }
  auto audio=scene.step(game,pads);(void)audio;
  const bool fight=m.Read16(0xff8000)==2&&m.Read16(0xff8004)==4&&m.Read16(0xff8008)==4;
  if(fight){if(stage>=0&&m.Read16(0xff8100)!=stage*2)throw std::runtime_error("Original selection loaded a different stage");++fighting;int camera=m.Read16(0xff82a2);left=std::min(left,camera);right=std::max(right,camera);if(previousFight)maxCameraStep=std::max(maxCameraStep,std::abs(camera-previousCamera));previousCamera=camera;}previousFight=fight;
  if(f%100==0||f==2100||f==3100){log<<f<<' '<<m.Read16(0xff8000)<<' '<<m.Read16(0xff8004)<<' '<<m.Read16(0xff8008)<<' '<<m.Read16(0xff800c)<<' '<<m.Read16(0xff8100)/2<<' '<<m.Read16(0xff82a2)<<' '<<m.Read16(0xff82c4)<<' '<<m.Read16(0xff82c6)<<' '<<scene.stageLines()<<'\n';log.flush();}
  if(f==1100||f==1600||f==2100||f==2600||f==3100)picture(out/(std::to_string(f)+".ppm"),original?m.Picture():scene.picture().pixels.data(),original?384:512);
 }
 if(m.cpu.interpreted||m.soundCpu.interpreted)throw std::runtime_error("Interpreter used");
 std::cout<<"ALPHA2_GOLD_RULES fields=3200 fight_fields="<<fighting<<" camera="<<left<<".."<<right<<" max_camera_step="<<maxCameraStep<<" motion_assist="<<motionAssist<<" original="<<original<<" interpreted=0/0\n";
 if(!fighting)throw std::runtime_error("No battle in cold review");return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
