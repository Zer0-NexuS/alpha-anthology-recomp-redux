#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "game_platform.hpp"
#include "unzip.h"
extern "C" void upper_trap(uint32_t code){throw std::runtime_error("guest_trap_"+std::to_string(code));}
extern "C" void ps2_gif_fifo_write(ps2_gif*,uint128_t,int){throw std::runtime_error("PS2_GIF_output");}
int main(int argc,char** argv){try{
 const std::string bank="hyper_project/build/hyper_banks/", zip="hyper_project/deliverables/hsfan.zip";
 unzFile z=unzOpen64(zip.c_str());if(!z)throw std::runtime_error("zip open");
 auto load=[&](const std::string& name)->std::vector<uint8_t>{
  auto path=bank+name;
  if(std::filesystem::exists(path)){std::ifstream f(path,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
  if(unzLocateFile(z,name.c_str(),1))throw std::runtime_error("asset missing "+name);
  unz_file_info64 info{};if(unzGetCurrentFileInfo64(z,&info,nullptr,0,nullptr,0,nullptr,0))throw std::runtime_error("asset info");
  std::vector<uint8_t> out(info.uncompressed_size);if(unzOpenCurrentFile(z))throw std::runtime_error("asset open");
  size_t offset=0;while(offset<out.size()){int n=unzReadCurrentFile(z,out.data()+offset,std::min<size_t>(out.size()-offset,0x40000));if(n<=0)throw std::runtime_error("asset read");offset+=n;}
  if(unzCloseCurrentFile(z))throw std::runtime_error("asset crc");return out;
 };
 NativeGame game(load);
 unsigned end=argc>1?std::atoi(argv[1]):2400;
 // P1 begins on Ryu, P2 enters the versus selection on Ken.
 // Optional arguments are frame:number:pad events after 1900.
 struct Event{unsigned frame,duration;uint16_t pad;unsigned player;};std::vector<Event> input;
 for(int i=2;i<argc;++i){unsigned frame=0,pad=0,duration=1;const char* spec=argv[i];unsigned player=0;
  if(spec[0]=='p'&&spec[1]=='2'&&spec[2]==':'){player=1;spec+=3;}
  int fields=std::sscanf(spec,"%u:%x:%u",&frame,&pad,&duration);if(fields<2||!duration)throw std::runtime_error("bad event");input.push_back({frame,duration,uint16_t(pad),player});}
 for(unsigned i=0;i<end;++i){uint16_t p1=i==1400?0x800:0,p2=i==1850?0x800:0;
  for(auto event:input)if(i>=event.frame&&i<event.frame+event.duration)(event.player?p2:p1)=event.pad;
  if(std::getenv("HYPER_PROBE_SHIN_MODIFIER")&&i>=2281&&i<2450&&readmem<uint8_t>(&game.memory,0xb88502)==36)
   writemem<uint8_t>(&game.memory,0xb8851b,0x80);
  if(std::getenv("HYPER_PROBE_SHIN_INTERNAL")&&i>=2450&&readmem<uint8_t>(&game.memory,0x19d0839)==2&&readmem<uint8_t>(&game.memory,0xb88517)==0x10)
   writemem<uint8_t>(&game.memory,0xb88502,36);
  game.tick(p1,p2);game.sound_acknowledge();
  if(std::getenv("HYPER_PROBE_SHIN_INTERNAL")&&i>=2450&&readmem<uint8_t>(&game.memory,0x19d0839)==2&&readmem<uint8_t>(&game.memory,0xb88517)==0x10)
   writemem<uint8_t>(&game.memory,0xb88502,36);
  if(std::getenv("HYPER_PROBE_SHIN_COMMIT")&&i>=2450){
   auto& m=game.memory;
   if(readmem<uint8_t>(&m,0x19d0839)==2)writemem<uint8_t>(&m,0x19d0839,36);
  }
  if(std::getenv("HYPER_PROBE_BOSS_MATCH")&&i>=4000)writemem<uint8_t>(&game.memory,0xb8855d,1);
  if(const char* variant=std::getenv("HYPER_PROBE_VARIANT"))if(i==2280){
   unsigned id=std::atoi(variant);writemem<uint8_t>(&game.memory,0xb88502,id);writemem<uint8_t>(&game.memory,0xb88516,id);
  }
  if(const char* variant=std::getenv("HYPER_PROBE_P2_VARIANT"))if(i==2280){
   unsigned id=std::atoi(variant);writemem<uint8_t>(&game.memory,0xb88902,id);writemem<uint8_t>(&game.memory,0xb88916,id);
  }
  if(const char* portrait=std::getenv("HYPER_PROBE_PORTRAIT"))if(i==2280)writemem<uint8_t>(&game.memory,0xb88516,std::atoi(portrait));
  if(const char* character=std::getenv("HYPER_PROBE_CHARACTER"))if(i==2280)writemem<uint8_t>(&game.memory,0xb88502,std::atoi(character));
  if(const char* color=std::getenv("HYPER_PROBE_COLOR"))if(i==2280){writemem<uint8_t>(&game.memory,0xb88528,std::atoi(color));writemem<uint8_t>(&game.memory,0xb88561,std::atoi(color));}
  if(std::getenv("HYPER_PROBE_BOSS")&&i==2280){
   auto flag=readmem<uint8_t>(&game.memory,0xb8851b);
   writemem<uint8_t>(&game.memory,0xb8851b,flag|0x80);writemem<uint8_t>(&game.memory,0xb8855d,1);
  }
  if((i>=1850&&i%25==24)||i+1==end){
   auto& m=game.memory;printf("FRAME %u menu=%u select=%u fight=%u variant=%u,%u state=%u,%u hover=%u,%u grid=%u,%u boss=%02x,%02x chars=%02x,%02x sels=",i+1,readmem<uint8_t>(&m,0xb88083),readmem<uint8_t>(&m,0xb8808d),readmem<uint8_t>(&m,0xb880ac),game.final_bison[0],game.final_bison[1],readmem<uint8_t>(&m,0xb88404),readmem<uint8_t>(&m,0xb88804),readmem<uint8_t>(&m,0xb88502),readmem<uint8_t>(&m,0xb88902),readmem<uint8_t>(&m,0xb88412),readmem<uint8_t>(&m,0xb88416),readmem<uint8_t>(&m,0xb8855d),readmem<uint8_t>(&m,0xb8895d),readmem<uint8_t>(&m,0x19d0839),readmem<uint8_t>(&m,0x19d083a));
   for(uint32_t a=0xb88080;a<0xb880a0;++a)printf("%02x",readmem<uint8_t>(&m,a));
   printf(" cursor=");for(uint32_t a=0x19d0830;a<0x19d0850;++a)printf("%02x",readmem<uint8_t>(&m,a));puts("");
  }
  if(i+1==2281||i+1==2290||i+1==2291||i+1==2292||i+1==2300||i+1==end){
   game.video->set_bison_preview(false,false);
   game.video->render(game.generation);
   char file[100];std::snprintf(file,sizeof(file),"build/palette_raw_%04u.rgb565",i+1);std::ofstream raw(file,std::ios::binary);raw.write((char*)game.video->frame.data(),game.video->frame.size()*2);
   game.render();std::snprintf(file,sizeof(file),"build/palette_final_%04u.rgb565",i+1);std::ofstream out(file,std::ios::binary);out.write((char*)game.video->frame.data(),game.video->frame.size()*2);
#ifdef HYPER_OWNER_TRACE
   std::snprintf(file,sizeof(file),"build/palette_owner_%04u.bin",i+1);std::ofstream owner(file,std::ios::binary);owner.write((char*)game.video->debug_owner.data(),game.video->debug_owner.size()*4);
#endif
   auto& m=game.memory;printf("PALSTATE frame=%u hover=%u portrait=%u modifier=%u color28=%u color61=%u flag=%u\n",i+1,readmem<uint8_t>(&m,0xb88502),readmem<uint8_t>(&m,0xb88516),readmem<uint8_t>(&m,0xb8851b),readmem<uint8_t>(&m,0xb88528),readmem<uint8_t>(&m,0xb88561),readmem<uint8_t>(&m,0xb8855d));
   uint32_t base=readmem<uint32_t>(&m,0xbe2180);if(!(readmem<uint8_t>(&m,0xbe21a0)&1))base+=0x2000;
   std::snprintf(file,sizeof(file),"build/palette_obj_%04u.bin",i+1);std::ofstream objects(file,std::ios::binary);std::vector<uint8_t> buf(900*8);m.ram.read(base,buf.data(),buf.size());objects.write((char*)buf.data(),buf.size());
   uint32_t palette=readmem<uint32_t>(&m,0xbe2114);std::snprintf(file,sizeof(file),"build/palette_ram_%04u.bin",i+1);std::ofstream colors(file,std::ios::binary);std::vector<uint8_t> palbuf(4096);m.ram.read(palette,palbuf.data(),palbuf.size());colors.write((char*)palbuf.data(),palbuf.size());
  }
 }
 if(std::getenv("HYPER_PROBE_RAM")){std::vector<uint8_t> ram(game.memory.ram.size());game.memory.ram.read(0,ram.data(),ram.size());std::ofstream out("hyper_project/build/select_probe_final.ram",std::ios::binary);out.write((char*)ram.data(),ram.size());}
 unzClose(z);
}catch(const std::exception& e){std::fprintf(stderr,"SELECT_PROBE_FAILURE %s\n",e.what());return 1;}}
