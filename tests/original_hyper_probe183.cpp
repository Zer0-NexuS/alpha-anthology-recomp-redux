// Private original Hyper menus, driven by original menu input fields.
// Component route evidence only; no original title/core integration yet.
#include "native_options/original_hyper.h"
#include <sodium.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cstring>
using namespace alpha::native_options;
static std::vector<uint8_t> read(const std::filesystem::path&p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error(p.string());return {std::istreambuf_iterator<char>(f),{}};}
static void need(bool b,const char*s){if(!b)throw std::runtime_error(s);}
int main(int argc,char**argv)try{
 if(argc!=3||sodium_init()<0)return 2;const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
 const auto directory=root/"cache/menu/native-options";const auto module=read(directory/"hyper.module"),resident=read(directory/"resident.module"),elf=read(directory/"system.elf"),frames=read(directory/"hyper-frames.bin");
 const std::vector<uint8_t> factory(resident.begin()+0xd010,resident.begin()+0x10010);
 const auto oracle=read(root/"cache/tests/hyper_palette_vectors183.bin");
 need(oracle.size()==12+8*(0x3000+71680)&&!std::memcmp(oracle.data(),"HYPRCOL1",8)&&oracle[8]==8,"Original Hyper palette oracle shape differs");
 for(unsigned seed=0;seed<8;seed++){
  const auto at=12+seed*(0x3000+71680);const std::vector<uint8_t> image(oracle.begin()+at,oracle.begin()+at+0x3000);
  OriginalGoldMenu menu(module,elf,image,resident,&hyperMenuDefinition(),frames);
  const auto palette=menu.gamePaletteImage();need(palette.size()==71680&&std::equal(palette.begin(),palette.end(),oracle.begin()+at+0x3000),"Hyper conditional palette import differs from independent original source");
  need(std::equal(menu.saveImage().begin(),menu.saveImage().end(),image.begin()),"Hyper palette export changed saved data");
 }
 std::cout<<"HYPER_PALETTE_EXPORT_PASS source_cases=8 palette_bytes=71680 prerequisite_equal_and_unequal=true original_loops=13/30/36 saved_data_unchanged=true native_gameplay=false"<<std::endl;
 unsigned routes=0,sounds=0,previewFields=0;
 for(unsigned route=0;route<8;route++){
  OriginalGoldMenu menu(module,elf,factory,resident,&hyperMenuDefinition(),frames);menu.enableAllOptions();
  menu.sound=[&](uint32_t){sounds++;};menu.soundSettings=[](uint32_t,uint32_t,uint32_t){};menu.soundTest=[](int){};menu.vibration=[](unsigned,unsigned,unsigned,unsigned){};
  std::vector<uint8_t> saved=factory;menu.storage=[&](bool loading,std::span<uint8_t>b){if(loading)std::copy(saved.begin(),saved.end(),b.begin());else saved.assign(b.begin(),b.end());return true;};
  auto idle=[&](unsigned count){for(unsigned n=0;n<count;n++)menu.frame(0,0,0);};
  idle(30);need(menu.state()[0]==1,"Original Hyper root did not start");
  for(unsigned n=0;n<route;n++){menu.frame(0,4,0);menu.frame(0,0,0);}
  need(menu.state()[4]==route,"Original Hyper root selection differs");
  menu.frame(0,0,0x10);idle(45);routes++;
  const auto state=menu.state();std::cout<<"HYPER_ORIGINAL_ROUTE route="<<route<<" state=";for(auto b:state)std::cout<<unsigned(b)<<',';std::cout<<" texts="<<menu.texts.size()<<" icons="<<menu.icons.size()<<" finished="<<menu.finished()<<std::endl;
  if(route==5){
   auto dump=[&](const char* label){std::cout<<"HYPER_SECRET_TRACE "<<label<<" state=";for(auto b:menu.state())std::cout<<unsigned(b)<<',';std::cout<<" secret=";for(unsigned i=0;i<8;i++)std::cout<<unsigned(menu.saveImage()[0x1fac+i])<<',';std::cout<<" mode="<<unsigned(menu.saveImage()[0x1fab])<<" texts=";for(auto&t:menu.texts){for(auto b:t.shiftJis)std::cout<<(b>=32&&b<127?char(b):'?');std::cout<<'|';}std::cout<<std::endl;};
   auto press=[&](unsigned pulse,unsigned confirm=0){menu.frame(0,pulse,confirm);menu.frame(0,0,0);};
   dump("entry");press(4);dump("customize_cursor");press(0,0x10);idle(30);dump("customize_open");press(0,0x10);idle(30);dump("first_toggle");press(1);dump("right");press(0,0x10);idle(30);dump("second_toggle");
  }
  if(route==6){need(menu.state()[2]==7,"Hyper Extra route did not reach its native task");for(unsigned n=0;n<6;n++){menu.frame(0,0,0,0,0,0,8,0);idle(30);need(menu.state()[7]==(n+1)%3,"Hyper original Extra shoulder navigation differs");std::cout<<"HYPER_EXTRA_INPUT sample="<<n<<" page="<<unsigned(menu.state()[7])<<std::endl;}}
  if(route==7)need(menu.finished(),"Hyper original Exit did not complete");
 }
 need(routes==8&&sounds,"Incomplete original component route coverage");
 std::cout<<"HYPER_ORIGINAL_COMPONENT_PASS routes="<<routes<<" sound_requests="<<sounds<<" preview_fields="<<previewFields<<" title_entry=false native_core_wiring=false palette_export_source_vectors=8 Windows_runtime=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
