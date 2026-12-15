// Read-only discovery via ordinary inputs; branched snapshots are discovery,
// not fresh playable/default roster acceptance. No game RAM/cursor writes.
#include "../src/native_game.h"
#include <sodium.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iomanip>
static void need(bool b,const char*s){if(!b)throw std::runtime_error(s);}
static void show(alpha::NativeGame&g,const char*name){
 auto&m=g.machine();std::cout<<name<<" frame="<<m.frame<<" mode="<<std::hex<<m.Read16(0xff8000)<<","<<m.Read16(0xff8004)<<","<<m.Read16(0xff8008)<<","<<m.Read16(0xff800c)<<" cursor="<<unsigned(m.Read8(0xff5331))<<std::dec<<std::endl;
 for(unsigned player=0;player<2;player++){std::cout<<"PLAYER"<<player+1<<"_FIRST128=";for(unsigned n=0;n<128;n++)std::cout<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(m.Read8(0xff8400+player*0x400+n));std::cout<<std::dec<<std::endl;}
}
static void picture(alpha::NativeGame&g,const std::filesystem::path&p){auto&m=g.machine();const unsigned w=m.PictureWidth();need(w>=384&&w<=512,"Gem native raster width differs");std::ofstream f(p,std::ios::binary);f<<"P6\n"<<w<<" 224\n255\n";for(unsigned n=0;n<w*224;n++){auto c=m.Picture()[n];const char bytes[]={char(c),char(c>>8),char(c>>16)};f.write(bytes,3);}need(bool(f),"Gem original raster write failed");}
int main(int argc,char**argv)try{
 if(argc!=3||sodium_init()<0)return 2;const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
 auto a=std::make_shared<alpha::Assets>(root/"build/runtime/gemfighter");alpha::NativeGame g(a);g.machine().drawing=false;
 for(unsigned f=0;f<700;f++){
  const unsigned p=f>=360&&f<364?0x400u:f>=430&&f<434?0x10u:0u;g.machine().drawing=f==650;g.step({p,p});if(f%30==0)show(g,("BOOT_"+std::to_string(f)).c_str());if(f==650)picture(g,out/"Gem_Original_Field650.ppm");
 }
 show(g,"BASELINE");const auto state=g.save();std::ofstream saved(out/"Discovery_Baseline.state",std::ios::binary);saved.write(reinterpret_cast<const char*>(state.data()),state.size());saved.close();
 for(unsigned player=0;player<2;player++)for(unsigned direction:{1u,2u,4u,8u}){
  g.load(state);g.machine().drawing=false;
  for(unsigned f=0;f<40;f++){rhk::net::Pads p{};if(f<3)(player?p.p2:p.p1)=direction;g.machine().drawing=f==39;g.step(p);}
  const auto name="P"+std::to_string(player+1)+"_Direction"+std::to_string(direction);show(g,name.c_str());picture(g,out/(name+".ppm"));
 }
 need(!g.machine().cpu.interpreted&&!g.machine().soundCpu.interpreted,"Gem roster discovery interpreted code");std::cout<<"GEM_ROSTER_TRACE ordinary_inputs=true RAM_cursor_assists=false snapshots_for_discovery_only=true playable_acceptance=false interpreted=0/0 Windows_runtime=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
