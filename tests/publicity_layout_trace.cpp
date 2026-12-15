// Private native layout audit; never linked into a Windows player.
#include "../src/publicity/game_data.h"
#include "../third_party/publicity-cps2recomp/machine/machine.h"
#include <set>
#include <cstdio>
int main(int argc,char**argv){try{
 if(argc<3)return 2;auto rom=alpha::publicity::load(argv[1],false);cps2recomp::Machine m(rom);
 m.cpuMode=cps2recomp::M68K::Mode::Native;m.soundMode=cps2recomp::Z80::Mode::Native;m.ownPicture=false;m.Reset();m.nativeVideo.recording=true;
 std::filesystem::create_directories(argv[2]);std::set<unsigned> frames{1500,2000,2200,2400,2900,2950,3000,3050,3100,3200,4000,5000,6000};
 for(unsigned f=0;f<6000;++f){m.players[0]=0;if(f>=2100&&f<2110)m.players[0]=1<<10;if((f>=2300&&f<2310)||(f>=2500&&f<2510))m.players[0]=1<<4;if(f>=2800&&f%60<10)m.players[0]=(1<<4)|(1<<7);if(argc>3){m.players[1]=0;if(f>=2100&&f<2110)m.players[1]=1<<10;if((f>=2300&&f<2310)||(f>=2500&&f<2510))m.players[1]=1<<4;}m.RunFrame();m.audio.clear();
  if(!frames.contains(f+1))continue;auto folder=std::filesystem::path(argv[2])/std::to_string(f+1);std::filesystem::create_directories(folder);
  std::ofstream(folder/"ram.bin",std::ios::binary).write(reinterpret_cast<const char*>(m.ram.data()),m.ram.size());
  std::ofstream(folder/"video.bin",std::ios::binary).write(reinterpret_cast<const char*>(m.videoRam.data()),m.videoRam.size());
  cps2recomp::NativeVideo::FrameData data;if(m.nativeVideo.LastFrame(data)){
   std::ofstream raster(folder/"raster.txt");for(const auto&t:data.raster->Tiles())raster<<t.entry<<' '<<std::hex<<t.entryTile<<' '<<t.tile<<' '<<t.attributes<<' '<<std::dec<<t.x<<' '<<t.y<<'\n';
   std::ofstream regs(folder/"layers.txt");for(unsigned y=0;y<224;y++){const auto&l=data.layers[y];regs<<y;for(unsigned n=0;n<3;n++)regs<<' '<<std::hex<<l.maps[n]<<' '<<l.scroll[n][0]<<' '<<l.scroll[n][1];regs<<' '<<l.videoControl<<' '<<l.layerControl<<std::dec<<'\n';}
  }
  auto*out=std::fopen((folder/"objects.txt").c_str(),"w");const auto*p=m.ObjectsToCome();for(unsigned n=0;n<256;++n){unsigned x=(p[8*n]<<8)|p[8*n+1],y=(p[8*n+2]<<8)|p[8*n+3],c=(p[8*n+4]<<8)|p[8*n+5],a=(p[8*n+6]<<8)|p[8*n+7];if((a&0xff00)==0xff00)break;std::fprintf(out,"%3u %04x %04x %04x %04x\n",n,x,y,c,a);}std::fclose(out);
  std::printf("%u state=%04x/%04x/%04x/%04x camera=%04x/%04x ends=%04x/%04x stage=%04x\n",f+1,m.Read16(0xff8000),m.Read16(0xff8004),m.Read16(0xff8008),m.Read16(0xff800c),m.Read16(0xff82a0),m.Read16(0xff82a2),m.Read16(0xff82c4),m.Read16(0xff82c6),m.Read16(0xffae00));
 }
 return 0;
}catch(const std::exception&e){std::fprintf(stderr,"%s\n",e.what());return 1;}}
