// Original Upper title-logo default check. OFF uses the typed settings API;
// ON uses the owner default and original startup service. No RAM setting assist.
#include "../src/native_game.h"
#include <sodium.h>
#include <filesystem>
#include <fstream>
#include <iostream>
static void need(bool ok,const char*why){if(!ok)throw std::runtime_error(why);}
static void ppm(const std::filesystem::path&p,const uint32_t*data){std::ofstream f(p,std::ios::binary);f<<"P6\n384 224\n255\n";for(unsigned n=0;n<384*224;++n){const auto c=data[n];char rgb[]={char(c),char(c>>8),char(c>>16)};f.write(rgb,3);}need(bool(f),"Upper picture write failed");}
int main(int argc,char** argv)try{
 if(argc!=3||sodium_init()<0)return 2;const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
 auto assets=std::make_shared<alpha::Assets>(root/"build/runtime/upper");need(assets->upper,"Requires original Anthology PS2 Upper");
 alpha::NativeGame off(assets),on(assets);alpha::UpperOptions offSettings;offSettings.secret[5]=0;off.upperOptions(offSettings);off.wideGameplay(false);on.wideGameplay(false);
 const auto source=assets->rom.program;
 need(std::equal(source.begin()+0x120c,source.begin()+0x1212,std::array<uint8_t,6>{0x08,0x2d,0,0,0xc3,0x76}.begin()),"Original Upper Arrow reader fingerprint differs");
 unsigned ccrCases=0;
 for(unsigned value=0;value<256;++value)for(unsigned flags=0;flags<32;++flags){
  auto&m=on.machine();auto&c=m.cpu;m.Write8(0xff4376,value);c.a[5]=0xff8000;c.a[7]=0xff7000;c.flagC=flags&1;c.flagV=flags&2;c.flagZ=flags&4;c.flagN=flags&8;c.flagX=flags&16;const auto d=c.d,a=c.a;c.CallGuest(0x120c);
  need(c.flagZ==!(value&1)&&c.flagC==bool(flags&1)&&c.flagV==bool(flags&2)&&c.flagN==bool(flags&8)&&c.flagX==bool(flags&16)&&c.d==d&&c.a==a,"Upper Arrow original native reader/CCR differs");++ccrCases;
 }
 on.reset(0);unsigned changedFrames=0,totalDifferences=0,captured=0;std::ofstream trace(out/"Title_Arrow_Trace.txt");
 for(unsigned f=0;f<900;++f){
  off.machine().drawing=on.machine().drawing=f>=400;
  const rhk::net::Pads pads{f>=360&&f<363?0x400u:0u,0};auto a=off.step(pads),b=on.step(pads);need(a.audio==b.audio,"Upper logo setting changed original audio");
  auto&m=on.machine();if(f%30==0)trace<<f<<' '<<m.Read16(0xff8000)<<' '<<m.Read16(0xff8004)<<' '<<unsigned(m.Read8(0xff4376))<<'\n';
  if(f>=410){need(m.Read8(0xff4376)==1,"Upper Arrow owner default was overwritten");
   unsigned count=0,left=384,right=0,top=224,bottom=0;
   for(unsigned n=0;n<384*224;++n)if((m.Picture()[n]&0xffffff)!=(off.machine().Picture()[n]&0xffffff)){++count;left=std::min(left,n%384);right=std::max(right,n%384);top=std::min(top,n/384);bottom=std::max(bottom,n/384);}
   if(count){++changedFrames;totalDifferences+=count;if(captured<3&&f>=450&&(captured==0||f%60==0)){
    ppm(out/("Upper_Arrow_OFF_"+std::to_string(f)+".ppm"),off.machine().Picture());ppm(out/("Upper_Arrow_ON_"+std::to_string(f)+".ppm"),m.Picture());
    std::cout<<"UPPER_ARROW_TITLE_FRAME field="<<f<<" mode="<<m.Read16(0xff8000)<<" pixels="<<count<<" bounds="<<left<<','<<top<<','<<right<<','<<bottom<<std::endl;++captured;
   }}
  }
 }
 need(changedFrames&&captured,"Upper Arrow flag did not change actual original title pixels");need(assets->rom.program==source&&assets->rom.opcodes==source,"Upper Arrow changed source/opcodes");
 need(!off.machine().cpu.interpreted&&!off.machine().soundCpu.interpreted&&!on.machine().cpu.interpreted&&!on.machine().soundCpu.interpreted,"Interpreted instructions");
 std::cout<<"UPPER_ARROW_EFFECT_PASS original_flag_reader_CCR_cases="<<ccrCases<<" changed_title_frames="<<changedFrames<<" compared_changed_pixels="<<totalDifferences<<" audio_exact=true source_unchanged=true diagnostic_setting_byte_assist=none original_native_default_ON=true disk_persistence_pending=true interpreted=0/0 private_software=true Windows_runtime=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
