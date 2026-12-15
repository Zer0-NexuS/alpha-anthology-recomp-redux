// Hyper codecs versus original factory bytes and actual original UI rows.
#include "native_options/original_hyper.h"
#include "native_options/original_save.h"
#include <sodium.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <algorithm>
using namespace alpha::native_options;
static void need(bool b,const char*s){if(!b)throw std::runtime_error(s);}
static std::vector<uint8_t> read(const std::filesystem::path&p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error(p.string());return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char**argv)try{
 if(argc!=3||sodium_init()<0)return 2;const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
 const auto dir=root/"cache/menu/native-options";const auto resident=read(dir/"resident.module");const std::vector<uint8_t> factory(resident.begin()+0xd010,resident.begin()+0x10010);
 need(hyperSettingsFromImage(factory)==alpha::HyperOptions{},"Original Hyper factory defaults differ");unsigned rejected=0;
 auto reject=[&](auto run){try{run();}catch(const std::exception&){rejected++;return;}throw std::runtime_error("Invalid Hyper contract input accepted");};
 for(unsigned seed=0;seed<1024;seed++){
  alpha::HyperOptions settings;for(unsigned n=0;n<5;n++)settings.values[n]=(seed*17+n*29)%(settings.maximum[n]+1);
  settings.opaqueSelectors={uint8_t(seed*23),uint8_t(seed*37)};settings.secondary=seed*53;
  for(unsigned n=0;n<3;n++)settings.extra[n]=uint8_t(seed*71+n*17);
  settings.versus={uint8_t(seed&1),uint8_t(seed>>1&1)};for(unsigned n=0;n<8;n++)settings.secret[n]=uint8_t(seed*31+n*73);
  for(unsigned n=0;n<32;n++)settings.playerSecret[n]=uint8_t(seed*47+n*29);
  settings.playerMasks={uint16_t(seed*541+137),uint16_t(seed*997+17)};settings.secretMode=seed%3==0?255:seed%3-1;
  auto image=factory;writeHyperSettings(image,settings);
  need(hyperSettingsFromImage(image)==settings&&alpha::HyperOptions::decode(settings.encode())==settings,"Hyper typed image/text roundtrip differs");
  for(unsigned n=0;n<image.size();n++){const bool allowed=(n>=0x1f9c&&n<0x1fa9)||n==0x1fab||(n>=0x1fac&&n<0x1fb4)||(n>=0x134&&n<0x154)||(n>=0x158&&n<0x15c);need(allowed||image[n]==factory[n],"Hyper settings changed an unrelated saved field");}
  need(decodeOriginalSave(encodeOriginalSave(image))==image,"Existing shared native codec lost Hyper fields");
 }
 for(unsigned n=0;n<5;n++){alpha::HyperOptions bad;bad.values[n]=bad.maximum[n]+1;need(!bad.valid(),"Hyper accepts invalid visible scalar");reject([&]{bad.encode();});auto image=factory;reject([&]{writeHyperSettings(image,bad);});need(image==factory,"Invalid Hyper write changed original data");}
 for(unsigned mode:{2,254}){alpha::HyperOptions bad;bad.secretMode=mode;reject([&]{bad.encode();});auto image=factory;image[0x1fab]=mode;reject([&]{hyperSettingsFromImage(image);});need(decodeOriginalSave(encodeOriginalSave(image))==image,"Inactive Hyper validation leaked into another title's generic save codec");}
 for(unsigned n=0;n<2;n++){alpha::HyperOptions bad;bad.versus[n]=2;reject([&]{bad.encode();});}
 reject([&]{alpha::HyperOptions::decode(alpha::UpperOptions{}.encode());});reject([&]{alpha::HyperOptions::decode(alpha::Alpha3Options{}.encode());});reject([&]{alpha::HyperOptions::decode(alpha::HyperOptions{}.encode()+"trailing");});reject([&]{alpha::HyperOptions::decode(std::string(4097,' '));});
 const auto module=read(dir/"hyper.module"),elf=read(dir/"system.elf"),frames=read(dir/"hyper-frames.bin");OriginalGoldMenu menu(module,elf,factory,resident,&hyperMenuDefinition(),frames);menu.enableAllOptions();menu.sound=[](uint32_t){};menu.soundSettings=[](uint32_t,uint32_t,uint32_t){};
 auto idle=[&]{for(unsigned n=0;n<30;n++)menu.frame(0,0,0);};auto press=[&](unsigned pulse,unsigned confirm=0){menu.frame(0,pulse,confirm);menu.frame(0,0,0);};idle();press(0,0x10);idle();
 for(unsigned row=0;row<7;row++){auto expected=hyperSettingsFromImage(menu.saveImage());if(row<5)expected.values[row]=(expected.values[row]+1)%(expected.maximum[row]+1);else expected.versus[row-5]^=1;press(1);need(hyperSettingsFromImage(menu.saveImage())==expected,"Hyper typed settings differ from actual original UI row");press(4);}
 std::cout<<"HYPER_CONTRACT_PASS original_factory_defaults=true roundtrip_cases=1024 opaque_selectors_secondary_preserved=true extended_player_bytes=32 player_masks_16bit=true Secret_mode_minus1_0_1=true original_UI_rows=7 strict_rejections="<<rejected<<" unrelated_saved_fields_unchanged=true foreign_title_validators_unchanged=true title_core_wiring=false Windows_runtime=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
