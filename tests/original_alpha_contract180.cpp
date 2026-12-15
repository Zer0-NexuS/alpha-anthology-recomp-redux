// Production codec/save helpers against Alpha's original factory image.
// Actual title entry, live core/audio and hardware acceptance are separate.
#include "native_options/original_alpha.h"
#include "native_options/original_save.h"
#include <sodium.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>

using namespace alpha::native_options;
static void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
static std::vector<uint8_t> read(const std::filesystem::path& path){
    std::ifstream f(path,std::ios::binary);need(bool(f),"Missing Alpha contract fixture");return {std::istreambuf_iterator<char>(f),{}};
}
int main(int argc,char**argv)try{
    if(argc!=3||sodium_init()<0)return 2;
    const std::filesystem::path root=argv[1],output=argv[2];std::filesystem::create_directories(output);
    const auto resident=read(root/"cache/menu/native-options/resident.module");
    need(resident.size()==81536,"Original resident size differs");
    const std::vector<uint8_t> factory(resident.begin()+0xd010,resident.begin()+0x10010);
    need(alphaSettingsFromImage(factory)==alpha::AlphaOptions{},"Alpha defaults differ from original factory data");
    unsigned rejected=0;
    auto reject=[&](auto operation){bool caught=false;try{operation();}catch(const std::exception&){caught=true;}need(caught,"Invalid Alpha data accepted");++rejected;};
    for(unsigned seed=0;seed<1024;++seed){
        alpha::AlphaOptions settings;
        for(unsigned i=0;i<settings.values.size();++i)settings.values[i]=(seed*17+i*29)%(settings.maximum[i]+1);
        for(unsigned i=0;i<3;++i)settings.extra[i]=uint8_t(seed*17+i*29);
        for(unsigned i=0;i<8;++i)settings.secret[i]=uint8_t(seed*53+i*37);
        settings.versus={uint8_t(seed&1),uint8_t(seed>>1&1)};settings.bgmVersion=seed>>2&1;
        auto edited=factory;writeAlphaSettings(edited,settings);
        need(alphaSettingsFromImage(edited)==settings,"Complete Alpha settings image roundtrip differs");
        need(alpha::AlphaOptions::decode(settings.encode())==settings,"Complete Alpha text codec roundtrip differs");
        for(unsigned i=0;i<factory.size();++i)
            need(edited[i]==factory[i]||(i>=0x15c&&i<0x165)||(i>=0x166&&i<0x169)||(i>=0x16c&&i<0x174),"Alpha settings changed another field/title");
        auto records=alphaRecordsFromImage(edited);
        for(unsigned i=0;i<records.size();++i)records[i]=uint8_t(seed*31+i*7);
        const auto before=edited;writeAlphaRecords(edited,records);
        need(alphaRecordsFromImage(edited)==records,"Original Alpha160-byte record roundtrip differs");
        for(unsigned i=0;i<edited.size();++i)need(edited[i]==before[i]||(i>=0x18c&&i<0x22c),"Alpha records changed another field/title");
        need(decodeOriginalSave(encodeOriginalSave(edited))==edited,"Shared native save lost Alpha data");
    }
    for(unsigned i=0;i<6;++i){
        alpha::AlphaOptions bad;bad.values[i]=bad.maximum[i]+1;
        need(!bad.valid(),"Alpha scalar limit differs");
        reject([&]{bad.encode();});auto image=factory;
        reject([&]{writeAlphaSettings(image,bad);});need(image==factory,"Rejected Alpha setting modified the native image");
    }
    for(unsigned offset:{0x15fu,0x162u,0x163u,0x164u}){
        auto raw=encodeOriginalSave(factory);raw[80+offset]=offset==0x15f?4:2;
        crypto_hash_sha256(raw.data()+48,raw.data()+80,raw.size()-80);
        reject([&]{decodeOriginalSave(raw);});
    }
    reject([&]{alpha::AlphaOptions::decode(alpha::GoldOptions{}.encode());});
    reject([&]{alpha::AlphaOptions::decode(alpha::Alpha2Options{}.encode());});
    reject([&]{alpha::AlphaOptions::decode(alpha::Zero2AlphaOptions{}.encode());});
    reject([&]{alpha::AlphaOptions::decode(alpha::AlphaOptions{}.encode()+"trailing");});
    reject([&]{alpha::AlphaOptions::decode(std::string(4097,' '));});
    for(unsigned size:{159,161}){auto image=factory;std::vector<uint8_t> records(size);reject([&]{writeAlphaRecords(image,records);});need(image==factory,"Rejected record span damaged the native image");}
    const auto module=read(root/"cache/menu/native-options/alpha.module"),elf=read(root/"cache/menu/native-options/system.elf");
    OriginalGoldMenu menu(module,elf,factory,resident,&alphaMenuDefinition());menu.enableAllOptions();
    menu.sound=[](uint32_t){};menu.soundSettings=[](uint32_t,uint32_t,uint32_t){};
    for(unsigned i=0;i<30;++i)menu.frame(0,0,0);
    menu.frame(0,0,0x10);menu.frame(0,0,0);
    for(unsigned i=0;i<30;++i)menu.frame(0,0,0);
    const auto original=alphaSettingsFromImage(menu.saveImage());menu.frame(0,1,0);menu.frame(0,0,0);
    need(alphaSettingsFromImage(menu.saveImage()).values[0]==(original.values[0]+1)%8,"Typed contract differs from actual original menu edit");
    std::cout<<"ALPHA_CONTRACT_PASS factory_defaults=true settings_and_records_roundtrips=1024 record_bytes=160 bgm_choices=2 extra_opaque_bits_preserved=true unrelated_fields_unchanged=true strict_rejections="<<rejected<<" actual_original_menu_edit=true production_title_entry=false actual_music=false\n";
    return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
