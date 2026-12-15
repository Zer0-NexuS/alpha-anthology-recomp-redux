// Exercise e253's additional Game Option actions with source-owned defaults.
#include "native_options/original_alpha3.h"
#include "native_options/original_save.h"
#include <sodium.h>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace alpha::native_options;
static std::vector<uint8_t> read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Missing e253 navigation input");return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char** argv)try{
 if(argc!=2||sodium_init()<0)return 2;const std::filesystem::path root=argv[1];
 const auto resident=read(root/"cache/menu/native-options/resident.module");
 std::vector<uint8_t> image(resident.begin()+0xd010,resident.begin()+0x10010);const auto factory=image;
 image[0x36c]^=0x40;
 OriginalGoldMenu m(read(root/"cache/menu/native-options/alpha3.module"),read(root/"cache/menu/native-options/system.elf"),image,resident,&alpha3MenuDefinition(),read(root/"cache/menu/native-options/alpha3-frames.bin"));
 m.enableAllOptions();m.sound=[](uint32_t){};m.soundSettings=[](uint32_t,uint32_t,uint32_t){};
 auto idle=[&]{for(unsigned n=0;n<30;++n)m.frame(0,0,0);};
 auto press=[&](unsigned pulse,unsigned confirm=0){m.frame(0,pulse,confirm);m.frame(0,0,0);};
 auto show=[&](const char* s){std::cout<<s<<" state=";for(auto b:m.state())std::cout<<unsigned(b)<<',';std::cout<<" settings="<<alpha3SettingsFromImage(m.saveImage()).encode()<<" records_factory="<<(alpha3RecordsFromImage(m.saveImage())==alpha3RecordsFromImage(factory))<<std::endl;};
 idle();press(0,0x10);idle();press(1);show("Difficulty");
 for(unsigned n=0;n<9;++n)press(4);show("ScoreBefore");press(0,0x10);idle();show("ScoreConfirm");press(0,0x10);idle();show("ScoreAfter");
 press(4);show("DefaultBefore");press(0,0x10);idle();show("DefaultAfter");
 if(alpha3RecordsFromImage(m.saveImage())!=alpha3RecordsFromImage(factory))throw std::runtime_error("Original SCORE RESET failed to replace changed record");
 if(alpha3SettingsFromImage(m.saveImage())!=alpha::Alpha3Options{})throw std::runtime_error("Original DEFAULT fields differ");
 std::cout<<"ALPHA3_NAVIGATION_PASS score_reset_changes_record=true source_factory_exact=true default_exact=true\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
