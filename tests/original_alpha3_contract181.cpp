// Production Alpha3 codecs/save helpers versus original factory data and UI.
#include "native_options/original_alpha3.h"
#include "native_options/original_save.h"
#include <sodium.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace alpha::native_options;
static void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
static std::vector<uint8_t> read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);need(bool(f),"Missing original Alpha3 contract input");return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char** argv)try{
    if(argc!=3||sodium_init()<0)return 2;const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
    const auto resident=read(root/"cache/menu/native-options/resident.module");need(resident.size()==81536,"Original resident size differs");
    const std::vector<uint8_t> factory(resident.begin()+0xd010,resident.begin()+0x10010);
    need(alpha3SettingsFromImage(factory)==alpha::Alpha3Options{},"Alpha3 defaults differ from original source");
    unsigned rejected=0;
    auto reject=[&](auto run){try{run();}catch(const std::exception&){++rejected;return;}throw std::runtime_error("Invalid Alpha3 data accepted");};
    for(unsigned seed=0;seed<1024;++seed){
        alpha::Alpha3Options settings;
        for(unsigned i=0;i<7;++i)settings.values[i]=(seed*17+i*29)%(settings.maximum[i]+1);
        settings.secondary=uint8_t(seed*37+53);
        for(unsigned i=0;i<3;++i)settings.extra[i]=uint8_t(seed*17+i*29);
        for(unsigned i=0;i<8;++i)settings.secret[i]=uint8_t(seed*53+i*37);
        settings.versus={uint8_t(seed&1),uint8_t(seed>>1&1)};
        auto image=factory;writeAlpha3Settings(image,settings);
        need(alpha3SettingsFromImage(image)==settings&&alpha::Alpha3Options::decode(settings.encode())==settings,"Alpha3 typed image/text roundtrip differs");
        for(unsigned i=0;i<image.size();++i)need(image[i]==factory[i]||(i>=0x33c&&i<0x349)||(i>=0x34c&&i<0x354),"Alpha3 settings changed another field/title");
        std::array<uint8_t,2784> records;for(unsigned i=0;i<records.size();++i)records[i]=uint8_t(seed*31+i*7);
        const auto before=image;writeAlpha3Records(image,records);auto expected=records;
        for(unsigned row=0;row<174;++row){expected[row*16+12]=0;expected[row*16+15]=row/29;}
        need(alpha3RecordsFromImage(image)==expected,"Alpha3 canonical records differ from source normalization");
        for(unsigned i=0;i<image.size();++i)need(image[i]==before[i]||(i>=0x36c&&i<0xe4c),"Alpha3 records changed another field/title");
        need(decodeOriginalSave(encodeOriginalSave(image))==image,"Shared native save lost Alpha3 fields");
    }
    for(unsigned i=0;i<7;++i){alpha::Alpha3Options bad;bad.values[i]=bad.maximum[i]+1;need(!bad.valid(),"Alpha3 scalar accepted invalid selector");reject([&]{bad.encode();});auto image=factory;reject([&]{writeAlpha3Settings(image,bad);});need(image==factory,"Rejected Alpha3 scalar damaged saved image");}
    for(unsigned i=0;i<2;++i){alpha::Alpha3Options bad;bad.versus[i]=2;reject([&]{bad.encode();});}
    for(unsigned offset:{0x33cu,0x33du,0x33eu,0x33fu,0x340u,0x341u,0x342u,0x344u,0x345u}){
        auto bad=encodeOriginalSave(factory);bad[80+offset]=255;crypto_hash_sha256(bad.data()+48,bad.data()+80,bad.size()-80);reject([&]{decodeOriginalSave(bad);});
    }
    for(auto text:{alpha::AlphaOptions{}.encode(),alpha::Alpha2Options{}.encode(),alpha::GoldOptions{}.encode(),alpha::Zero2AlphaOptions{}.encode(),alpha::GameOptions{}.encode(),alpha::Alpha3Options{}.encode()+"trailing",std::string(4097,' ')})reject([&]{alpha::Alpha3Options::decode(text);});
    for(unsigned size:{2783,2785}){auto image=factory;std::vector<uint8_t> bad(size);reject([&]{writeAlpha3Records(image,bad);});need(image==factory,"Rejected Alpha3 records damaged saved image");}
    const auto module=read(root/"cache/menu/native-options/alpha3.module"),elf=read(root/"cache/menu/native-options/system.elf"),frames=read(root/"cache/menu/native-options/alpha3-frames.bin");
    OriginalGoldMenu menu(module,elf,factory,resident,&alpha3MenuDefinition(),frames);menu.enableAllOptions();menu.sound=[](uint32_t){};menu.soundSettings=[](uint32_t,uint32_t,uint32_t){};
    auto idle=[&]{for(unsigned n=0;n<30;++n)menu.frame(0,0,0);};
    auto press=[&](unsigned pulse,unsigned confirm=0){menu.frame(0,pulse,confirm);menu.frame(0,0,0);};
    idle();press(0,0x10);idle();
    for(unsigned row=0;row<9;++row){
        auto expected=alpha3SettingsFromImage(menu.saveImage());
        if(row<7)expected.values[row]=(expected.values[row]+1)%(expected.maximum[row]+1);else expected.versus[row-7]^=1;
        press(1);need(alpha3SettingsFromImage(menu.saveImage())==expected,"Alpha3 typed contract differs from its actual original UI row");press(4);
    }
    std::cout<<"ALPHA3_CONTRACT_PASS factory_defaults=true complete_settings_records_roundtrips=1024 record_bytes=2784 raw_secondary_preserved=true raw_secret_and_extra_preserved=true normalized_record_classes=true native_ui_rows=9 strict_rejections="<<rejected<<" unrelated_saved_fields_unchanged=true production_title_entry=false\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
