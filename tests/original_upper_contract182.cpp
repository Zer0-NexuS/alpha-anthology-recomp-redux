// Production Upper codecs/save helpers versus original factory data and UI.
#include "native_options/original_upper.h"
#include "native_options/original_save.h"
#include <sodium.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace alpha::native_options;
static void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
static std::vector<uint8_t> read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);need(bool(f),"Missing original Upper contract input");return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char** argv)try{
    if(argc!=3||sodium_init()<0)return 2;const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
    const auto resident=read(root/"cache/menu/native-options/resident.module");need(resident.size()==81536,"Original resident size differs");
    const std::vector<uint8_t> factory(resident.begin()+0xd010,resident.begin()+0x10010);
    auto ownerDefaults=alpha::UpperOptions{};ownerDefaults.secret[5]=0;need(upperSettingsFromImage(factory)==ownerDefaults,"Upper source factory defaults differ");need(alpha::UpperOptions{}.secret[5]==1,"Owner Upper Arrow default is absent");
    unsigned rejected=0;
    auto reject=[&](auto run){try{run();}catch(const std::exception&){++rejected;return;}throw std::runtime_error("Invalid Upper data accepted");};
    for(unsigned seed=0;seed<1024;++seed){
        alpha::UpperOptions settings;
        for(unsigned i=0;i<7;++i)settings.values[i]=(seed*17+i*29)%(settings.maximum[i]+1);
        settings.secondary=uint8_t(seed*37+53);
        for(unsigned i=0;i<3;++i)settings.extra[i]=uint8_t(seed*17+i*29);
        for(unsigned i=0;i<8;++i)settings.secret[i]=uint8_t(seed*53+i*37);
        settings.versus={uint8_t(seed&1),uint8_t(seed>>1&1)};
        auto image=factory;writeUpperSettings(image,settings);
        need(upperSettingsFromImage(image)==settings&&alpha::UpperOptions::decode(settings.encode())==settings,"Upper typed image/text roundtrip differs");
        for(unsigned i=0;i<image.size();++i)need(image[i]==factory[i]||(i>=0xf5c&&i<0xf69)||(i>=0xf6c&&i<0xf74),"Upper settings changed another field/title");
        std::array<uint8_t,3360> records;for(unsigned i=0;i<records.size();++i)records[i]=uint8_t(seed*31+i*7);
        const auto before=image;writeUpperRecords(image,records);auto expected=records;
        for(unsigned row=0;row<210;++row){expected[row*16+12]=0;expected[row*16+15]=row/35;}
        need(upperRecordsFromImage(image)==expected,"Upper canonical records differ from source normalization");
        for(unsigned i=0;i<image.size();++i)need(image[i]==before[i]||(i>=0xf8c&&i<0x1cac),"Upper records changed another field/title");
        need(decodeOriginalSave(encodeOriginalSave(image))==image,"Shared native save lost Upper fields");
    }
    for(unsigned i=0;i<7;++i){alpha::UpperOptions bad;bad.values[i]=bad.maximum[i]+1;need(!bad.valid(),"Upper scalar accepted invalid selector");reject([&]{bad.encode();});auto image=factory;reject([&]{writeUpperSettings(image,bad);});need(image==factory,"Rejected Upper scalar damaged saved image");}
    for(unsigned i=0;i<2;++i){alpha::UpperOptions bad;bad.versus[i]=2;reject([&]{bad.encode();});}
    for(unsigned offset:{0xf5cu,0xf5du,0xf5eu,0xf5fu,0xf60u,0xf61u,0xf62u,0xf64u,0xf65u}){
        auto bad=encodeOriginalSave(factory);bad[80+offset]=255;crypto_hash_sha256(bad.data()+48,bad.data()+80,bad.size()-80);reject([&]{decodeOriginalSave(bad);});
    }
    for(auto text:{alpha::AlphaOptions{}.encode(),alpha::Alpha2Options{}.encode(),alpha::GoldOptions{}.encode(),alpha::Zero2AlphaOptions{}.encode(),alpha::GameOptions{}.encode(),alpha::UpperOptions{}.encode()+"trailing",std::string(4097,' ')})reject([&]{alpha::UpperOptions::decode(text);});
    for(unsigned size:{3359,3361}){auto image=factory;std::vector<uint8_t> bad(size);reject([&]{writeUpperRecords(image,bad);});need(image==factory,"Rejected Upper records damaged saved image");}
    const auto module=read(root/"cache/menu/native-options/upper.module"),elf=read(root/"cache/menu/native-options/system.elf"),frames=read(root/"cache/menu/native-options/upper-frames.bin");
    OriginalGoldMenu menu(module,elf,factory,resident,&upperMenuDefinition(),frames);menu.enableAllOptions();menu.sound=[](uint32_t){};menu.soundSettings=[](uint32_t,uint32_t,uint32_t){};
    auto idle=[&]{for(unsigned n=0;n<30;++n)menu.frame(0,0,0);};
    auto press=[&](unsigned pulse,unsigned confirm=0){menu.frame(0,pulse,confirm);menu.frame(0,0,0);};
    idle();press(0,0x10);idle();
    for(unsigned row=0;row<9;++row){
        auto expected=upperSettingsFromImage(menu.saveImage());
        if(row<7)expected.values[row]=(expected.values[row]+1)%(expected.maximum[row]+1);else expected.versus[row-7]^=1;
        press(1);need(upperSettingsFromImage(menu.saveImage())==expected,"Upper typed contract differs from its actual original UI row");press(4);
    }
    std::cout<<"UPPER_CONTRACT_PASS factory_defaults=true complete_settings_records_roundtrips=1024 record_bytes=3360 raw_secondary_preserved=true raw_secret_and_extra_preserved=true normalized_record_classes=true native_ui_rows=9 strict_rejections="<<rejected<<" unrelated_saved_fields_unchanged=true production_title_entry=false\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
