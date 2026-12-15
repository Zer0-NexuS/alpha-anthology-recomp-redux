// Original Upper Secret UI mapping probe; no player/default-change claim.
#include "native_options/original_upper.h"
#include <sodium.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iomanip>
using namespace alpha::native_options;
static std::vector<uint8_t> read(const std::filesystem::path&p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error(p.string());return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char** argv)try{
 if(argc!=2||sodium_init()<0)return 2;const std::filesystem::path root=argv[1];
 const auto module=read(root/"cache/anthology/modules/X_0350.dec"),elf=read(root/"cache/anthology/system/SLUS_213.17"),resident=read(root/"cache/anthology/modules/X_0203.dec");
 const auto frames=read(root/"cache/menu/native-options/upper-frames.bin");
 const std::vector<uint8_t> factory(resident.begin()+0xd010,resident.begin()+0x10010);
 OriginalGoldMenu menu(module,elf,factory,resident,&upperMenuDefinition(),frames);menu.enableAllOptions();menu.sound=[](uint32_t){};menu.soundSettings=[](uint32_t,uint32_t,uint32_t){};menu.soundTest=[](int){};
 auto idle=[&]{for(unsigned n=0;n<30;++n)menu.frame(0,0,0);};auto press=[&](unsigned pulse,unsigned confirm=0){menu.frame(0,pulse,confirm);menu.frame(0,0,0);};
 auto state=[&]{for(auto v:menu.state())std::cout<<unsigned(v)<<',';};
 idle();std::cout<<"UPPER_ORIGINAL_ROOT texts="<<menu.texts.size()<<" state=";state();std::cout<<std::endl;
 for(unsigned n=0;n<5;++n)press(4);press(0,0x10);idle();std::cout<<"UPPER_ORIGINAL_SECRET texts="<<menu.texts.size()<<" state=";state();std::cout<<std::endl;
 press(4);press(0,0x10);idle();std::cout<<"UPPER_ORIGINAL_CUSTOMIZE texts="<<menu.texts.size()<<" state=";state();std::cout<<std::endl;
 unsigned arrow=0;const std::vector<uint8_t> baseline(menu.saveImage().begin(),menu.saveImage().end());
 for(unsigned n=0;n<26;++n){
  if(n==16)press(4);
  const std::vector<uint8_t> before(menu.saveImage().begin(),menu.saveImage().end());press(0,0x10);
  std::cout<<"UPPER_SECRET_SWITCH step="<<n<<" state=";state();std::cout<<" delta=";
  unsigned differences=0;for(unsigned i=0;i<before.size();++i)if(before[i]!=menu.saveImage()[i]){std::cout<<std::hex<<i<<':'<<unsigned(before[i]^menu.saveImage()[i])<<','<<std::dec;++differences;if(i==0xf71&&(before[i]^menu.saveImage()[i])==1){if(n!=22||menu.state()[12]!=6||menu.state()[13]!=1)throw std::runtime_error("Original Arrow star coordinate differs");++arrow;std::cout<<" LOGO_ARROW_UI_SWITCH ";}}
  std::cout<<" fields="<<differences<<std::endl;
  if(differences!=1)throw std::runtime_error("Original Secret cursor did not toggle exactly one saved switch");
  if(n==15||n==22){for(const auto&t:menu.texts){std::cout<<"UPPER_SECRET_TEXT x="<<t.x<<" y="<<t.y<<" color="<<std::hex<<t.color<<" data=";for(auto v:t.shiftJis)std::cout<<std::setw(2)<<std::setfill('0')<<unsigned(v);std::cout<<std::dec<<'\n';}}
  press(0,0x10);press(1);
 }
 std::cout<<"UPPER_SECRET_FULL_GRID active_switches=26 rows=16,10\n";
 if(arrow!=1||!std::equal(baseline.begin(),baseline.end(),menu.saveImage().begin()))throw std::runtime_error("Original Arrow mapping or restored saved image differs");
 std::cout<<"UPPER_SECRET_UI_MAPPING_PROBE_PASS saved_F71_mask01_row2_star7=true all26_switches_reversible=true runtime_effect_verified=false default_changed=false player_wiring=false full_grid_mapped=true\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
