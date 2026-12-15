#include "../src/native_game.h"
#include <sodium.h>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
std::unique_ptr<alpha::NativeGame> game;
unsigned tick=0;
void context(){if(!game)return;auto &m=game->machine();std::fprintf(stderr,"HYPER_ROUTE_CONTEXT tick=%u pc=%06X mode=%04X/%04X/%04X actors=%04X,%04X ids=%02X,%02X cursor=%02X,%02X\n",tick,m.cpu.pc,m.Read16(0xFF8000),m.Read16(0xFF8004),m.Read16(0xFF8008),m.Read16(0xFF8400),m.Read16(0xFF8800),m.Read8(0xFF8503),m.Read8(0xFF8903),m.Read8(0xFF845C),m.Read8(0xFF885C));}
int main(int argc,char **argv)try{
 if(argc!=4||sodium_init()<0)return 2;
 auto assets=std::make_shared<alpha::Assets>(argv[1]);if(!assets->hyper)return 2;
 game=std::make_unique<alpha::NativeGame>(assets);game->wideGameplay(true);std::atexit(context);
 if(const char *changed=std::getenv("HYPER_TEST_CHDIR"))std::filesystem::current_path(changed);
 const int route=std::stoi(argv[2]);const unsigned frames=std::stoul(argv[3]);unsigned fight=0;
 for(tick=0;tick<frames;++tick){
  unsigned p1=0,p2=0;
  if(tick>=90&&tick<94)p1=p2=0x400;
  if(tick>=180&&(tick-180)%120<4&&tick<2044)p1=p2=0x10;
  for(int n=0;n<(route&3);++n)if(tick>=340+unsigned(n)*12&&tick<344+unsigned(n)*12)p1|=2;
  for(int n=0;n<((route>>2)&3);++n)if(tick>=340+unsigned(n)*12&&tick<344+unsigned(n)*12)p2|=2;
  if((route&16)&&tick>=416&&tick<424)p1|=0x400;
  if((route&32)&&tick>=416&&tick<424)p2|=0x400;
  game->step({p1,p2});auto &m=game->machine();
  if(tick%120==0||tick==299||tick==304||tick==419||tick==424||tick==539||tick==544)context();
  fight+=m.Read16(0xFF8000)==2&&m.Read16(0xFF8004)==4&&m.Read16(0xFF8008)==6;
 }
 if(!fight)throw std::runtime_error("route did not reach battle");
 std::printf("HYPER_ROUTE_OK route=%d frames=%u fighting=%u interpreted=%llu,%llu ids=%02X,%02X\n",route,frames,fight,(unsigned long long)game->machine().cpu.interpreted,(unsigned long long)game->machine().soundCpu.interpreted,game->machine().Read8(0xFF8503),game->machine().Read8(0xFF8903));
 game.reset();return 0;
}catch(const std::exception &e){std::fprintf(stderr,"HYPER_ROUTE_ERROR %s\n",e.what());return 2;}
