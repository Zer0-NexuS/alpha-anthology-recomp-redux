// Development raster evidence of the maintained native MIX stage audit route.
#include "../src/scene_composition.h"
#include "../src/mix_training.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <array>
void need(bool yes,const char *s){if(!yes)throw std::runtime_error(s);}
void shot(const std::filesystem::path &p,alpha::NativeGame& game){auto pixels=alpha::ReadMixFrame(game);std::ofstream out(p,std::ios::binary);out<<"P6\n"<<cps2recomp::Video::kTurboWidth<<' '<<cps2recomp::Video::kTurboHeight<<"\n255\n";for(auto v:pixels){const char rgb[]{char(v),char(v>>8),char(v>>16)};out.write(rgb,3);}need(bool(out),"Frame output failed");}
int main(int argc,char **argv)try{
 if(argc!=3||sodium_init()<0)return 2;auto assets=std::make_shared<alpha::Assets>(argv[1]);need(assets->mix,"Pinned MIX assets required");alpha::NativeGame game(assets);auto &m=game.machine();m.drawing=false;
 for(unsigned n=0;n<1900;++n){uint16_t p1=0,p2=0;for(unsigned start:{1340u,1380u})if(n>=start&&n<start+4)p2=0x400;if(n>=1340&&n<1344)p1=0x400;for(unsigned confirm:{1400u,1440u,1480u,1600u,1780u,1860u})if(n>=confirm&&n<confirm+6)p1=p2=0x10;if(n>=1720&&n<1752){p1=cps2recomp::kRight;p2=cps2recomp::kLeft;}if(n>=1800&&n<1824){p1=cps2recomp::kLeft;p2=cps2recomp::kRight;}game.step({p1,p2});}
 need(alpha::mix_training::selecting(m),"MIX selector checkpoint differs");const auto select=game.save();
 constexpr std::array stages{0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,20,21,22,24,25,26,27,28,29};std::vector<uint8_t> hooks(0x9270/2+1);hooks.back()=1;
 for(const int stage:stages){game.load(select);auto &b=game.machine();b.cpu.ownHooked=hooks.data();b.cpu.ownHookedSize=0x9272;b.cpu.ownContext=&stage;b.cpu.ownHook=[](cps2recomp::M68K& c,uint32_t){c.Write(0xff8100,1,*static_cast<const int*>(c.ownContext)*2);return false;};
  const auto out=std::filesystem::path(argv[2])/std::to_string(stage);std::filesystem::create_directories(out);std::ofstream trace(out/"poses.csv");trace<<"pose,field,stage,camera,left,right,interpreted_main,interpreted_sound\n";
  for(unsigned n=0;n<1640;++n){uint16_t walking=n>=725&&n<1030?cps2recomp::kLeft:n>=1100&&n<1550?cps2recomp::kRight:0,p1=walking;if(n==1050||n==1570)p1|=cps2recomp::kUp;if(n==1070||n==1180||n==1590)p1|=cps2recomp::kPunch3;if(n==1380)p1|=cps2recomp::kKick3;
   const char *pose=n==715?"center":n==1039?"left":n==1560?"right":n==1090?"left-jump":n==1610?"right-jump":nullptr;b.drawing=pose;game.step({p1,walking});if(!pose)continue;
   need(alpha::mix_training::fighting(b)&&b.Read16(0xff8100)==stage*2,"MIX did not reach the selected native fight");shot(out/(std::string(pose)+".ppm"),game);trace<<pose<<','<<n<<','<<stage<<','<<b.Read16(0xff8290)<<','<<b.Read16(0xff82c4)<<','<<b.Read16(0xff82c6)<<','<<b.cpu.interpreted<<','<<b.soundCpu.interpreted<<'\n';}
  need(!b.cpu.interpreted&&!b.soundCpu.interpreted,"MIX used the interpreter");b.cpu.ownHooked=nullptr;b.cpu.ownHookedSize=0;b.cpu.ownContext=nullptr;b.cpu.ownHook=nullptr;std::cout<<"MIX_STAGE "<<stage<<" captures=5 interpreted=0/0\n"<<std::flush;
 }
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
