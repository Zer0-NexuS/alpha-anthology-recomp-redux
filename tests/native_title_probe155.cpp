// Private original-controller title routing probe, not a player.
#include "../src/scene_composition.h"
#include <fstream>
#include <iostream>
#include <sodium.h>
#include <sstream>
static void ppm(const std::filesystem::path&p,const uint32_t*b,int w){std::ofstream o(p,std::ios::binary);o<<"P6\n"<<w<<" 224\n255\n";for(int i=0;i<w*224;++i){char c[]={char(b[i]),char(b[i]>>8),char(b[i]>>16)};o.write(c,3);}}
int main(int argc,char**argv)try{
 if(argc!=3||sodium_init()<0)return 2;auto a=std::make_shared<alpha::Assets>(argv[1]);auto out=std::filesystem::path(argv[2]);std::filesystem::create_directories(out);
 for(unsigned direction:{1u,2u,4u,8u}){
  alpha::NativeGame g(a);g.machine().drawing=false;std::ofstream log(out/(std::to_string(direction)+".txt"));std::string previous;
  for(unsigned f=0;f<850;++f){uint64_t pad=f>=360&&f<363?0x400:0;
   if(f>=410&&f<730&&(f-410)%40<3)pad=direction;
   if(f>=750&&f<753)pad=0x10;
   if(f%40==9||f==849)g.machine().drawing=true;else g.machine().drawing=false;
   g.step({pad,0});auto&m=g.machine();std::ostringstream s;
   s<<"cc="<<unsigned(m.Read8(0xffc001))<<","<<unsigned(m.Read8(0xffe10e))<<","<<unsigned(m.Read8(0xffe10f))<<" "<<m.Read16(0xff8000)<<','<<m.Read16(0xff8004)<<','<<m.Read16(0xff8008)<<','<<m.Read16(0xff800c)<<" cursor "<<std::hex<<unsigned(m.Read8(a->modeCursor()))<<" near ";
   for(unsigned i=0;i<8;++i)s<<unsigned(m.Read8(a->modeCursor()-1+i))<<',';
   if(previous!=s.str()||pad){log<<f<<' '<<s.str()<<" pad "<<pad<<'\n';previous=s.str();}
   if(f==409||f==449||f==489||f==529){std::ofstream dump(out/(std::to_string(direction)+"-"+std::to_string(f)+".ram"),std::ios::binary);dump.write(reinterpret_cast<const char*>(m.ram.data()),m.ram.size());}
   if(g.machine().drawing&&f>=369)ppm(out/(std::to_string(direction)+"-"+std::to_string(f)+".ppm"),m.Picture(),m.PictureWidth());
  }
  if(g.machine().cpu.interpreted||g.machine().soundCpu.interpreted)throw std::runtime_error("Unexpected interpretation");
 }
 std::cout<<"NATIVE_TITLE_PROBE directions=4 original_fields=3400 RAM_assist=false resume=false interpreted=0/0\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
