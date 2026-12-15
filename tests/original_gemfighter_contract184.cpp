// Own Gem codecs versus source factory data and actual compiled original UI.
#include "native_options/original_gemfighter.h"
#include "native_options/original_save.h"
#include "game_records.h"
#include <sodium.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace alpha::native_options;
static void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
static std::vector<uint8_t> read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);need(bool(f),"Missing Gem contract input");return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char**argv)try{
    if(argc!=3||sodium_init()<0)return 2;
    const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
    const auto dir=root/"cache/menu/native-options";
    const auto module=read(root/"cache/anthology/modules/X_0536.dec"),resident=read(dir/"resident.module"),elf=read(dir/"system.elf");
    const std::vector<uint8_t> factory(resident.begin()+0xd010,resident.begin()+0x10010);
    need(gemfighterSettingsFromImage(factory)==alpha::GemFighterOptions{},"Gem original factory defaults differ");
    unsigned rejected=0;auto reject=[&](auto run){try{run();}catch(const std::exception&){rejected++;return;}throw std::runtime_error("Invalid Gem contract data accepted");};
    std::array<uint8_t,32> identity{};for(unsigned n=0;n<32;n++)identity[n]=n*17+3;
    for(unsigned seed=0;seed<1024;seed++){
        alpha::GemFighterOptions settings;
        for(unsigned n=0;n<6;n++)settings.values[n]=(seed*17+n*29)%(settings.maximum[n]+1);
        for(unsigned n=0;n<3;n++)settings.extra[n]=uint8_t(seed*71+n*17);
        for(unsigned n=0;n<8;n++)settings.secret[n]=uint8_t(seed*31+n*73);
        settings.versus={uint8_t(seed&1),uint8_t(seed>>1&1)};settings.nativeMode=uint8_t(seed);
        settings.playerWords={seed*0x172639abu+0x89abcdefu,seed*0x3197ad53u+0xfedcba98u};
        auto image=factory;writeGemFighterSettings(image,settings);
        need(gemfighterSettingsFromImage(image)==settings&&alpha::GemFighterOptions::decode(settings.encode())==settings,"Gem complete image/text roundtrip differs");
        for(unsigned n=0;n<image.size();n++){
            bool allowed=(n>=0x1dbc&&n<0x1dc4)||(n>=0x1dc6&&n<0x1dc9)||n==0x1dcb||(n>=0x1dcc&&n<0x1dd4)||(n>=0x124&&n<0x12c);
            need(allowed||image[n]==factory[n],"Gem settings changed an unrelated saved field/title");
        }
        std::array<uint8_t,160> records;for(unsigned n=0;n<records.size();n++)records[n]=uint8_t(seed*31+n*7);
        const auto before=image;writeGemFighterRecords(image,records);need(gemfighterRecordsFromImage(image)==records,"Gem own160record bytes differ");
        for(unsigned n=0;n<image.size();n++)need((n>=0x1dec&&n<0x1e8c)||image[n]==before[n],"Gem record write changed another title/field");
        need(decodeOriginalSave(encodeOriginalSave(image))==image,"Generic native document lost Gem opaque data");
        alpha::GameRecords typed;typed.gemfighter=true;typed.bytes.assign(records.begin(),records.end());
        need(typed.valid()&&typed.rows()==10&&alpha::GameRecords::decode(typed.encode(identity),identity,false,false,false,true)==typed,"Gem typed record file roundtrip differs");
    }
    for(unsigned n=0;n<6;n++){
        alpha::GemFighterOptions bad;bad.values[n]=bad.maximum[n]+1;need(!bad.valid(),"Gem invalid scalar accepted");reject([&]{bad.encode();});auto image=factory;reject([&]{writeGemFighterSettings(image,bad);});need(image==factory,"Rejected Gem scalar damaged image");image[0x1dbc+n]=bad.values[n];reject([&]{gemfighterSettingsFromImage(image);});
    }
    for(unsigned n=0;n<2;n++){alpha::GemFighterOptions bad;bad.versus[n]=2;reject([&]{bad.encode();});auto image=factory;reject([&]{writeGemFighterSettings(image,bad);});need(image==factory,"Rejected Gem versus damaged image");}
    for(unsigned n=0x70;n<0x80;n++){
        auto image=factory;image[n]=17;reject([&]{gemfighterSettingsFromImage(image);});const auto before=image;reject([&]{writeGemFighterSettings(image,alpha::GemFighterOptions{});});need(image==before,"Invalid Gem control write damaged another field");
        need(decodeOriginalSave(encodeOriginalSave(image))==image,"Gem eight-action validation leaked into another title's generic codec");
    }
    for(const auto& text:{alpha::HyperOptions{}.encode(),alpha::UpperOptions{}.encode(),alpha::Alpha3Options{}.encode(),alpha::AlphaOptions{}.encode(),alpha::GoldOptions{}.encode(),alpha::Alpha2Options{}.encode(),alpha::Zero2AlphaOptions{}.encode(),alpha::GameOptions{}.encode(),alpha::GemFighterOptions{}.encode()+"trailing",std::string(4097,' ')})reject([&]{alpha::GemFighterOptions::decode(text);});
    reject([&]{alpha::GemFighterOptions::decode("GEMNATIVE1\n4 1 0 4 1 1 0 0 0 0 0 0 0 0 0 0 0 0 0 4294967296 0 255\n");});
    for(unsigned size:{159,161}){auto image=factory;const auto before=image;std::vector<uint8_t> bad(size);reject([&]{writeGemFighterRecords(image,bad);});need(image==before,"Rejected Gem record size damaged image");}
    alpha::GameRecords records;records.gemfighter=true;records.bytes.resize(160);for(unsigned n=0;n<160;n++)records.bytes[n]=n*71+37;
    const auto encoded=records.encode(identity);
    for(unsigned kind=0;kind<7;kind++){
        auto bad=encoded;
        if(kind==0)bad.back()^=1;if(kind==1)bad.pop_back();if(kind==2)bad.push_back(0);if(kind==3)bad[16]^=1;if(kind==4)bad[8]=2;if(kind==5)bad[12]=159;if(kind==6)bad[0]^=1;
        reject([&]{alpha::GameRecords::decode(bad,identity,false,false,false,true);});
    }
    records.alpha1=true;need(!records.valid(),"Gem/Alpha simultaneous record profiles accepted");reject([&]{records.encode(identity);});records.alpha1=false;records.upper=true;need(!records.valid(),"Gem/Upper simultaneous record profiles accepted");
    // Existing profile byte counts and canonicalization contracts are unchanged.
    for(unsigned profile=0;profile<4;profile++){
        alpha::GameRecords old;old.upper=profile==1;old.gold=profile==2;old.alpha1=profile==3;old.bytes.resize(alpha::GameRecords::byteCount(old.upper,old.gold,old.alpha1));
        if(profile<2)for(unsigned n=0;n<old.rows();n++)old.bytes[n*16+15]=n/(old.upper?35:29);
        need(old.valid()&&alpha::GameRecords::decode(old.encode(identity),identity,old.upper,old.gold,old.alpha1)==old,"Existing record profile changed");
    }
    OriginalGoldMenu menu(module,elf,factory,resident,&gemfighterMenuDefinition());menu.enableAllOptions();menu.sound=[](uint32_t){};menu.soundSettings=[](uint32_t,uint32_t,uint32_t){};
    auto idle=[&]{for(unsigned n=0;n<30;n++)menu.frame(0,0,0);};auto press=[&](unsigned pulse,unsigned confirm=0){menu.frame(0,pulse,confirm);menu.frame(0,0,0);};idle();press(0,0x10);idle();
    for(unsigned row=0;row<8;row++){
        auto expected=gemfighterSettingsFromImage(menu.saveImage());if(row<6)expected.values[row]=(expected.values[row]+1)%(expected.maximum[row]+1);else expected.versus[row-6]^=1;
        press(1);need(gemfighterSettingsFromImage(menu.saveImage())==expected,"Gem typed contract differs from actual original UI row");press(4);
    }
    std::cout<<"GEM_CONTRACT_PASS original_factory_defaults=true settings_records_roundtrips=1024 raw32bit_words_preserved=true all256mode_bytes_preserved=true original_UI_rows=8 own_record_bytes=160 old_record_profiles=4 strict_rejections="<<rejected<<" unrelated_saved_fields_unchanged=true foreign_title_validation_unchanged=true title_core_wiring=false Windows_runtime=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
