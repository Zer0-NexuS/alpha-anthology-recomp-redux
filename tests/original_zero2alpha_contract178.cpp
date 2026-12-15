// Private source-contract verification; title/player integration is separate.
#include "native_options/original_zero2alpha.h"
#include "native_options/original_controls.h"
#include "native_options/original_save.h"
#include "original_zero2alpha_menu.h"
#include <sodium.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>

using namespace alpha::native_options;
static void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
static std::vector<uint8_t> read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);need(bool(f),"Missing Zero2Alpha contract fixture");return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char** argv)try{
    if(argc!=3||sodium_init()<0)return 2;
    const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
    const auto module=read(root/"cache/anthology/modules/X_0348.dec"),elf=read(root/"cache/anthology/system/SLUS_213.17"),resident=read(root/"cache/anthology/modules/X_0203.dec");
    const std::vector<uint8_t> factory(resident.begin()+0xd010,resident.begin()+0x10010);
    const auto vectors=read(root/"cache/tests/zero2alpha_controller_vectors178.bin");
    need(vectors.size()>12&&!std::memcmp(vectors.data(),"Z2NCTL01",8),"Invalid Zero2Alpha controller source vectors");
    auto u32=[&](unsigned at){return uint32_t(vectors[at])|uint32_t(vectors[at+1])<<8|uint32_t(vectors[at+2])<<16|uint32_t(vectors[at+3])<<24;};
    const auto count=u32(8);need(vectors.size()==12+17ull*count,"Invalid Zero2Alpha controller vector size");
    std::unique_ptr<OriginalGoldControls> controls;auto image=factory;
    for(unsigned row=0;row<count;++row){
        const auto at=12+17*row;
        if(vectors[at])controls=std::make_unique<OriginalGoldControls>(module,OriginalControlProfile::Zero2Alpha);
        need(bool(controls)&&controls->vibrationOffset()==0xa6,"Zero2Alpha control profile is unavailable");
        const unsigned player=vectors[at+1];image[0xb8+player]=vectors[at+2];
        const auto physical=uint16_t(vectors[at+3])|uint16_t(vectors[at+4])<<8;
        std::copy_n(vectors.begin()+at+5,8,image.begin()+0x40+player*8);
        const auto expected=uint16_t(vectors[at+13])|uint16_t(vectors[at+14])<<8;
        const auto raw=uint16_t(vectors[at+15])|uint16_t(vectors[at+16])<<8;
        need(controls->map(image,player,physical)==expected,"Zero2Alpha controller differs from original executed instructions");
        need(OriginalGoldControls::padWord(physical)==raw,"Zero2Alpha raw physical pad word differs");
    }
    // Independent, original compiled copy loop:8 Secret bytes plus3 Extra bytes.
    std::vector<uint8_t> memory(32*1024*1024),scratch(0x4000);
    constexpr uint32_t saved=0x1000000,native=0x1800000;
    auto pointer=[&](uint32_t at,unsigned n)->uint8_t*{
        if(at<memory.size()&&n<=memory.size()-at)return memory.data()+at;
        if(at>=0x70000000&&at-0x70000000+n<=scratch.size())return scratch.data()+at-0x70000000;
        throw std::runtime_error("Zero2Alpha copy oracle escaped bounded memory");
    };
    Context context;
    context.read=[&](uint32_t at,unsigned n){uint64_t value=0;auto p=pointer(at,n);for(unsigned i=0;i<n;++i)value|=uint64_t(p[i])<<(8*i);return value;};
    context.write=[&](uint32_t at,uint64_t value,unsigned n){auto p=pointer(at,n);for(unsigned i=0;i<n;++i)p[i]=value>>(8*i);};
    context.store(0x19e438,saved,4);context.store(0x70001114,native,4);
    for(unsigned seed=0;seed<1024;++seed){
        auto edited=factory;alpha::Zero2AlphaOptions settings;
        for(unsigned i=0;i<8;++i)settings.secret[i]=uint8_t(seed*53+i*37);
        settings.extra={uint8_t(seed*17),uint8_t(seed&63),uint8_t(seed*29)};
        settings.versus={uint8_t(seed&1),uint8_t((seed>>1)&1)};
        writeZero2AlphaSettings(edited,settings);
        need(zero2alphaSettingsFromImage(edited)==settings,"Zero2Alpha complete native settings did not roundtrip");
        need(alpha::Zero2AlphaOptions::decode(settings.encode())==settings,"Zero2Alpha complete text settings did not roundtrip");
        std::copy_n(edited.begin()+0xe5c,8,memory.begin()+saved+0xe5c);
        std::copy_n(edited.begin()+0xe56,3,memory.begin()+saved+0xe56);
        context.pc=0x4f03a8;unsigned calls=0;
        while(context.pc!=0x4f03f0){
            need(++calls<128,"Zero2Alpha original copy did not terminate");
            if(zero2alpha::dispatch(context))continue;
            need(context.pc==0x118a60,"Unexpected Zero2Alpha source copy call");
            const auto dst=uint32_t(context.get(4)),src=uint32_t(context.get(5)),n=uint32_t(context.get(6));
            need((dst==native-0x28ce&&src==saved+0xe5c&&n==8)||(dst==native-0x28ab&&src==saved+0xe56&&n==3),"Zero2Alpha source copy arguments differ");
            std::memmove(pointer(dst,n),pointer(src,n),n);context.put(2,dst);context.pc=uint32_t(context.get(31));
        }
        need(std::equal(settings.secret.begin(),settings.secret.end(),memory.begin()+native-0x28ce)&&std::equal(settings.extra.begin(),settings.extra.end(),memory.begin()+native-0x28ab),"Zero2Alpha Secret/Extra differs from original source copy");
        auto records=zero2alphaRecordsFromImage(edited);for(unsigned i=0;i<records.size();++i)records[i]=uint8_t(seed*31+i*7);
        const auto before=edited;writeZero2AlphaRecords(edited,records);need(zero2alphaRecordsFromImage(edited)==records,"Zero2Alpha225-byte record roundtrip differs");
        for(unsigned i=0;i<edited.size();++i)need(edited[i]==before[i]||(i>=0xe7c&&i<0xf5c)||i==0xe5a,"Zero2Alpha record write changed another native field");
        for(unsigned i=0;i<before.size();++i)need(before[i]==factory[i]||(i>=0xe4c&&i<0xe54)||(i>=0xe56&&i<0xe59)||(i>=0xe5c&&i<0xe64),"Zero2Alpha settings write changed another title or field");
        need(decodeOriginalSave(encodeOriginalSave(edited))==edited,"Complete native file did not preserve Zero2Alpha settings/records");
    }
    // Own e348 has fourteen Extra readers: the second byte has six active bits.
    alpha::Zero2AlphaOptions invalid;invalid.extra[1]=0x40;
    need(!invalid.valid(),"Zero2Alpha accepted an absent fifteenth Extra flag");
    unsigned invalidRejected=0;
    auto reject=[&](auto operation){bool caught=false;try{operation();}catch(const std::exception&){caught=true;}need(caught,"Zero2Alpha invalid/cross-title configuration was accepted");++invalidRejected;};
    reject([&]{invalid.encode();});
    auto guarded=factory;reject([&]{writeZero2AlphaSettings(guarded,invalid);});need(guarded==factory,"Rejected Zero2Alpha settings damaged native image");
    reject([&]{alpha::Zero2AlphaOptions::decode(alpha::Alpha2Options{}.encode());});
    auto invalidFile=encodeOriginalSave(factory);invalidFile[80+0xe57]=0x40;
    crypto_hash_sha256(invalidFile.data()+48,invalidFile.data()+80,invalidFile.size()-80);
    reject([&]{decodeOriginalSave(invalidFile);});
    need(invalidRejected==4,"Zero2Alpha strict configuration coverage differs");
    OriginalGoldMenu menu(module,elf,factory,resident,&zero2alphaMenuDefinition());menu.enableAllOptions();
    menu.sound=[](uint32_t){};menu.soundSettings=[](uint32_t,uint32_t,uint32_t){};
    menu.soundTest=[](int){};menu.vibration=[](unsigned,unsigned,unsigned,unsigned){};
    auto idle=[&](unsigned n=30){while(n--)menu.frame(0,0,0);};
    auto press=[&](uint16_t pulse=0,uint16_t confirm=0){menu.frame(0,pulse,confirm);menu.frame(0,0,0);};
    auto trace=[&](const char* label){std::cout<<label<<" state";for(auto v:menu.state())std::cout<<' '<<unsigned(v);std::cout<<" text_sources";for(auto& t:menu.texts)std::cout<<' '<<std::hex<<t.source;std::cout<<std::dec<<std::endl;};
    idle();for(unsigned i=0;i<5;++i)press(4);press(0,0x10);idle();trace("SECRET_ROUTE");
    // Own e348 has one dated preset; CUSTOMIZE is its second row.
    press(4);press(0,0x10);idle();trace("SECRET_CHOICE");
    auto expectedSecret=zero2alphaSettingsFromImage(menu.saveImage()).secret;
    std::cout<<"ZERO2ALPHA_SECRET_ENTER";for(auto v:expectedSecret)std::cout<<' '<<unsigned(v);std::cout<<std::endl;
    press(0,0x10);idle();expectedSecret[0]^=1;
    std::cout<<"ZERO2ALPHA_SECRET_CONFIRM";for(auto v:zero2alphaSettingsFromImage(menu.saveImage()).secret)std::cout<<' '<<unsigned(v);std::cout<<std::endl;
    need(zero2alphaSettingsFromImage(menu.saveImage()).secret==expectedSecret,"Zero2Alpha original CUSTOMIZE first native flag differs");
    press(1);press(0,0x10);idle();expectedSecret[0]^=8;
    const auto chosen=zero2alphaSettingsFromImage(menu.saveImage());
    std::cout<<"ZERO2ALPHA_SECRET_GRID";for(auto v:chosen.secret)std::cout<<' '<<unsigned(v);
    std::cout<<" state";for(auto v:menu.state())std::cout<<' '<<unsigned(v);std::cout<<std::endl;
    need(chosen.secret==expectedSecret,"Zero2Alpha original CUSTOMIZE did not retain its native defaults and toggled flags0/3");
    std::cout<<"ZERO2ALPHA_CONTRACT_PASS original_controller_vectors="<<count<<" profile3=true both_players=true rapid_exact=true original_secret_extra_copies=1024 full_settings_config_roundtrip=true own_records225=true unrelated_native_fields_unchanged=true original_secret_customize=true invalid_absent_flag_cross_title_rejected=4 player_title_path_pending=true\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
