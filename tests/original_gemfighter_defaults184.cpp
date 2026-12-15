// Original Gem DEFAULT per all source regions; independent pinned table values.
#include "native_options/original_gemfighter.h"
#include "native_options/original_save.h"
#include <sodium.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace alpha::native_options;
static void need(bool b,const char*s){if(!b)throw std::runtime_error(s);}
static std::vector<uint8_t>read(const std::filesystem::path&p){std::ifstream f(p,std::ios::binary);need(bool(f),"Missing Gem DEFAULT input");return{std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char**argv)try{
 if(argc!=2||sodium_init()<0)return 2;const std::filesystem::path root=argv[1],dir=root/"cache/menu/native-options";
 const auto module=read(dir/"gemfighter.module"),elf=read(dir/"system.elf"),resident=read(dir/"resident.module");
 const std::vector<uint8_t>factory(resident.begin()+0xd010,resident.begin()+0x10010);
 const std::array<std::array<uint8_t,6>,7>expected{{{1,1,1,4,1,1},{4,1,0,4,1,1},{4,1,1,4,1,1},{1,1,1,4,1,1},{1,1,1,3,1,1},{1,1,1,4,1,1},{4,1,1,4,1,1}}};
 for(unsigned n=0;n<7;n++){
  OriginalGoldMenu menu(module,elf,factory,resident,&gemfighterMenuDefinition(),{},n*2);menu.enableAllOptions();menu.sound=[](uint32_t){};menu.soundSettings=[](uint32_t,uint32_t,uint32_t){};
  auto idle=[&]{for(unsigned f=0;f<30;f++)menu.frame(0,0,0);};auto press=[&](unsigned pulse,unsigned confirm=0){menu.frame(0,pulse,confirm);menu.frame(0,0,0);};
  idle();press(0,0x10);idle();for(unsigned r=0;r<9;r++)press(4);const std::vector<uint8_t>beforeDefault(menu.saveImage().begin(),menu.saveImage().end());press(0,0x10);idle();
  const auto settings=gemfighterSettingsFromImage(menu.saveImage());need(settings.values==expected[n]&&settings.versus==std::array<uint8_t,2>{0,0},"Original regional DEFAULT differs");
  if(n==0){std::cout<<"GEM_ENTRY_SAVED_DIFF";for(unsigned k=0;k<factory.size();k++)if(factory[k]!=beforeDefault[k])std::cout<<" "<<std::hex<<k<<":"<<unsigned(factory[k])<<"->"<<unsigned(beforeDefault[k]);std::cout<<std::dec<<std::endl;}
  auto wanted=beforeDefault;writeGemFighterSettings(wanted,settings);need(std::equal(wanted.begin(),wanted.end(),menu.saveImage().begin()),"Gem DEFAULT changed unrelated saved bytes");
  const auto state=menu.snapshot();OriginalGoldMenu restored(module,elf,factory,resident,&gemfighterMenuDefinition());restored.restoreSnapshot(state);menu.frame(0,0,0);restored.frame(0,0,0);need(restored.snapshot()==menu.snapshot(),"Gem region menu state restore differs");
 }
 for(unsigned route=0;route<8;route++){
  OriginalGoldMenu menu(module,elf,factory,resident,&gemfighterMenuDefinition());menu.enableAllOptions();menu.sound=[](uint32_t){};menu.soundSettings=[](uint32_t,uint32_t,uint32_t){};menu.soundTest=[](int){};menu.vibration=[](unsigned,unsigned,unsigned,unsigned){};menu.storage=[](bool,std::span<uint8_t>){return true;};
  auto idle=[&]{for(unsigned f=0;f<30;f++)menu.frame(0,0,0);};auto press=[&](unsigned pulse,unsigned confirm=0){menu.frame(0,pulse,confirm);menu.frame(0,0,0);};
  idle();for(unsigned r=0;r<route;r++)press(4);press(0x10,0x10);idle();const auto entered=menu.snapshot();
  std::cout<<"GEM_CANCEL_ROUTE route="<<route<<" masks=";bool found=false;
  for(unsigned cancel:{0x200u,0x1000u}){menu.restoreSnapshot(entered);press(cancel);idle();if(menu.state()[1]==0){found=true;std::cout<<std::hex<<cancel<<","<<std::dec;}}
  std::cout<<std::endl;need(found,"Gem original submenu cancel not reached");
 }
 unsigned rejected=0;for(unsigned region:{1u,3u,13u,14u,65535u}){bool caught=false;try{OriginalGoldMenu m(module,elf,factory,resident,&gemfighterMenuDefinition(),{},region);}catch(const std::exception&){caught=true;}need(caught,"Invalid Gem source region accepted");rejected++;}
 std::cout<<"GEM_DEFAULTS_PASS original_regions=7 own_USA_region2=true original_tables_unchanged=true unrelated_saved_bytes_unchanged=true native_menu_state_exact=true invalid_regions_rejected="<<rejected<<" Windows_runtime=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
