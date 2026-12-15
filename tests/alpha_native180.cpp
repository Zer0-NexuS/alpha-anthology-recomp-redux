// Private actual native-core contracts, state/palette and title-controller route.
#include "../src/native_game.h"
#include "../src/game_records.h"
#include <sodium.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cstring>

static void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
static std::vector<uint8_t> read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);need(bool(f),"Missing Alpha native fixture");return {std::istreambuf_iterator<char>(f),{}};}
static void seal(std::vector<uint8_t>& b,unsigned version){
    for(unsigned i=0;i<4;++i){b[8+i]=version>>(i*8);b[12+i]=unsigned(b.size()-80)>>(i*8);}
    crypto_hash_sha256(b.data()+48,b.data()+80,b.size()-80);
}
static uint32_t u32(const std::vector<uint8_t>& b,unsigned at){return uint32_t(b[at])|uint32_t(b[at+1])<<8|uint32_t(b[at+2])<<16|uint32_t(b[at+3])<<24;}
int main(int argc,char**argv)try{
    if(argc!=3||sodium_init()<0)return 2;
    const std::filesystem::path root=argv[1],output=argv[2];std::filesystem::create_directories(output);
    auto assets=std::make_shared<alpha::Assets>(root/"build/runtime/alpha");need(assets->alpha1&&assets->hasNativeOptions(),"Alpha native capability required");
    alpha::NativeGame game(assets);auto& m=game.machine();
    const auto scalars=read(root/"cache/tests/alpha_scalar_vectors180.bin");
    need(scalars.size()==12+7680*15&&!std::memcmp(scalars.data(),"ALNSCL01",8)&&u32(scalars,8)==7680,"Alpha scalar vector shape differs");
    for(unsigned row=0;row<7680;++row){
        size_t at=12+row*15;alpha::AlphaOptions settings;
        for(auto& n:settings.values)n=scalars[at++];settings.bgmVersion=scalars[at++];settings.apply(m);
        for(auto address:alpha::AlphaOptions::addresses)need(m.Read8(address)==scalars[at++],"Alpha native scalar differs from original source");
        need(m.Read8(0xff81cf)==scalars[at++]&&m.Read8(0xff8199)==scalars[at++],"Alpha native BGM/readiness differs from original source");
    }
    const auto flags=read(root/"cache/tests/alpha_extra_source_vectors180.bin");
    need(flags.size()==12+5376*4&&!std::memcmp(flags.data(),"ALNFLG01",8)&&u32(flags,8)==5376,"Alpha Extra vector shape differs");
    unsigned flagCases=0;
    for(unsigned row=0;row<5376;++row){
        const auto at=12+row*4;const unsigned reader=flags[at],value=flags[at+1],expected=flags[at+2];
        const unsigned pc=0x47db8+reader*8,disp=(0xc952+reader/7)^1,bit=reader%7;
        const uint8_t code[]{8,0x2d,0,uint8_t(bit),uint8_t(disp>>8),uint8_t(disp),0x4e,0x75};
        need(std::equal(code,code+8,assets->rom.program.begin()+pc),"Alpha native Extra reader fingerprint differs");
        for(unsigned ccr=0;ccr<32;++ccr){
            m.Write8(0xff8000+int16_t(disp),value);auto& c=m.cpu;c.a[5]=0xff8000;c.a[7]=0xff7000;
            c.flagC=ccr&1;c.flagV=ccr&2;c.flagZ=ccr&4;c.flagN=ccr&8;c.flagX=ccr&16;
            const auto d=c.d,a=c.a;c.CallGuest(pc);
            need(c.flagZ==!expected&&c.d==d&&c.a==a&&c.flagC==bool(ccr&1)&&c.flagV==bool(ccr&2)&&c.flagN==bool(ccr&8)&&c.flagX==bool(ccr&16),"Alpha Extra result/CCR/registers differ");++flagCases;
        }
    }
    unsigned selectCases=0;
    for(unsigned byte=0;byte<256;++byte)for(unsigned selected=0;selected<4;++selected){
        m.players[0]=selected&1?0x800:0;m.players[1]=selected&2?0x800:0;
        m.Write8(0xff805a,byte);m.Write16(0xff8050,0x1234);m.Write16(0xff8054,0x5678);
        m.cpu.a[5]=0xff8000;m.cpu.a[7]=0xff7000;m.cpu.CallGuest(0x994);m.cpu.CallGuest(0x9b0);
        need(m.Read16(0xff84ba)==(0x1234u|(selected&1?0x8000:0))&&m.Read16(0xff88ba)==(0x5678u|(selected&2?0x8000:0)),"Alpha Select bridge lost attacks or read unrelated Start bits");selectCases+=2;
    }
    for(unsigned seed=0;seed<1024;++seed){
        alpha::AlphaOptions settings;
        for(unsigned i=0;i<6;++i)settings.values[i]=(seed*17+i*29)%(settings.maximum[i]+1);
        for(unsigned i=0;i<8;++i)settings.secret[i]=uint8_t(seed*53+i*37);
        for(unsigned i=0;i<3;++i)settings.extra[i]=uint8_t(seed*17+i*29);
        settings.versus={uint8_t(seed&1),uint8_t(seed>>1&1)};settings.bgmVersion=seed>>2&1;
        const auto before=m.ram;settings.apply(m);settings.applyVersus(m);
        for(unsigned i=0;i<8;++i)need(m.Read8((0xff4932u+i)^1u)==settings.secret[i],"Alpha Secret byte order differs");
        for(unsigned i=0;i<3;++i)need(m.Read8((0xff4952u+i)^1u)==settings.extra[i],"Alpha Extra byte order differs");
        need(m.Read8(0xff48e1)==settings.versus[0]&&m.Read8(0xff48e0)==settings.versus[1],"Alpha versus byte order differs");
        for(unsigned i=0;i<before.size();++i){
            bool allowed=i==0x8199||i==0x81cf||i==0x48e0||i==0x48e1;
            for(auto address:settings.addresses)allowed|=i==(address&65535);
            for(unsigned n=0;n<8;++n)allowed|=i==((0x4932u+n)^1u);
            for(unsigned n=0;n<3;++n)allowed|=i==((0x4952u+n)^1u);
            need(allowed||m.ram[i]==before[i],"Alpha options changed unrelated RAM");
        }
    }
    unsigned recordRejected=0;
    for(unsigned seed=0;seed<64;++seed){
        std::vector<uint8_t> source(160);for(unsigned i=0;i<160;++i){source[i]=uint8_t(seed*53+i*37);m.Write8(0xffaea0+(i^1),source[i]);}
        auto records=alpha::GameRecords::capture(m,false,false,true);
        need(records.alpha1&&records.rows()==10&&records.bytes==source&&records.valid(),"Alpha160-byte runtime capture differs");
        for(unsigned i=0;i<160;++i)m.Write8(0xffaea0+i,0xa5);const auto before=m.ram;records.restore(m);
        need(alpha::GameRecords::capture(m,false,false,true)==records,"Alpha runtime record restore differs");
        for(unsigned i=0;i<before.size();++i)need(m.ram[i]==before[i]||(i>=0xaea0&&i<0xaf40),"Alpha record restore changed unrelated RAM or a count tail");
        const auto encoded=records.encode(assets->identity);
        need(alpha::GameRecords::decode(encoded,assets->identity,false,false,true)==records,"Alpha record file roundtrip differs");
        for(unsigned kind=0;kind<5;++kind){auto bad=encoded;
            if(kind==0)bad.back()^=1;if(kind==1)bad.pop_back();if(kind==2)bad.push_back(0);if(kind==3)bad[16]^=1;if(kind==4)bad[8]=2;
            bool caught=false;try{alpha::GameRecords::decode(bad,assets->identity,false,false,true);}catch(const std::exception&){caught=true;}
            need(caught,"Invalid Alpha record file accepted");++recordRejected;
        }
    }
    alpha::AlphaOptions settings;settings.secret[0]=3;
    for(unsigned bgm=0;bgm<2;++bgm){
        settings.bgmVersion=bgm;game.alphaOptions(settings);game.reset(0);game.machine().drawing=false;
        for(unsigned field=0;field<300&&!game.recordsReady();++field)game.step({});
        need(game.recordsReady()&&game.machine().Read8(0xff81cf)==bgm,"Alpha natural initialization did not apply BGM/readiness");
        for(unsigned i=0;i<8;++i)need(game.machine().Read8((0xff4932u+i)^1u)==settings.secret[i],"Alpha initialization lost Secret bytes");
    }
    const auto empty=game.save();need(empty[8]==13,"Alpha state version differs");
    std::cout<<"ALPHA_STATE_CHECK phase=version13"<<std::endl;
    alpha::NativeGame restored(assets);restored.load(empty);
    need(restored.save()==empty&&restored.alphaOptions()==settings,"Alpha complete state13 differs");
    // Archive::Vec stores an eight-byte element count, followed here by two
    // request flags, eight Secret bytes and one BGM choice.
    constexpr size_t paletteMetadata=sizeof(uint64_t)+2+8+1;
    constexpr size_t optionMetadata=6+3+2+1;
    auto legacy=empty;legacy.resize(legacy.size()-paletteMetadata);legacy.erase(legacy.end()-optionMetadata-1,legacy.end()-1);seal(legacy,6);
    std::cout<<"ALPHA_STATE_CHECK phase=legacy6"<<std::endl;
    restored.load(legacy);need(restored.save()==empty&&restored.alphaOptions()==settings,"Alpha legacy6 did not recover original RAM options");
    const auto original=assets->rom.program;
    std::vector<uint8_t> colors(original.begin()+0xfcd10,original.begin()+0xfcd10+13*1024);colors[2]^=1;
    game.alphaPalettes(colors);const auto colored=game.save();
    for(unsigned i=0;i<colors.size();++i)need(game.machine().Read8(0xfcd10+i)==colors[i],"Alpha live palette data view differs");
    need(assets->rom.program==original&&assets->rom.opcodes==original,"Alpha palette edit changed shared source/opcode bytes");
    restored.load(colored);need(restored.save()==colored,"Alpha palette cold restoration differs");
    auto negative=colors;negative[2]^=2;restored.alphaPalettes(negative);need(restored.machine().Read8(0xfcd12)!=colors[2],"Alpha palette negative control did not differ");
    restored.load(colored);restored.reset(0);
    for(unsigned i=0;i<colors.size();++i)need(restored.machine().Read8(0xfcd10+i)==colors[i],"Alpha reset lost own palette table");
    restored.load(colored);unsigned stateRejected=0;
    for(unsigned kind=0;kind<9;++kind){auto bad=colored;
        if(kind==0){bad.pop_back();seal(bad,13);}if(kind==1)seal(bad,12);if(kind==2)bad.back()^=1;
        if(kind==3){bad[bad.size()-11]=2;seal(bad,13);}if(kind==4){bad[bad.size()-10]=2;seal(bad,13);}
        const size_t paletteHeader=bad.size()-colors.size()-paletteMetadata;
        const size_t optionStart=paletteHeader-1-optionMetadata;
        if(kind==5){bad.back()=2;seal(bad,13);}if(kind==6){bad[optionStart+3]=4;seal(bad,13);}
        if(kind==7){bad[optionStart+11]=2;seal(bad,13);}
        if(kind==8){std::fill_n(bad.begin()+paletteHeader,sizeof(uint64_t),0);seal(bad,13);}
        bool caught=false;try{restored.load(bad);}catch(const std::exception&){caught=true;}
        need(caught&&restored.save()==colored,"Malformed Alpha state changed the active game");++stateRejected;
    }
    for(unsigned confirm:{0x10u,0x80u}){
        settings={};game.alphaOptions(settings);game.reset(0);game.machine().drawing=false;
        for(unsigned field=0;field<610;++field){
            game.step({field>=360&&field<363?0x400u:field>=410&&field<573&&(field-410)%40<3?1u:0,0});
            need(!game.takeOriginalOptionRequest(),"Alpha requested OPTION before selection");
            if(field%30==0)std::cout<<"ALPHA_TITLE_TRACE field="<<field<<" mode="<<game.machine().Read16(0xff8000)<<" cursor="<<unsigned(game.machine().Read8(assets->modeCursor()))<<std::endl;
        }
        std::cout<<"ALPHA_TITLE_SELECTION confirm="<<confirm<<" mode="<<game.machine().Read16(0xff8000)<<" cursor="<<unsigned(game.machine().Read8(assets->modeCursor()))<<std::endl;
        need(game.machine().Read8(assets->modeCursor())==5,"Alpha original title could not navigate to OPTION");
        bool request=false;for(unsigned field=0;field<120&&!request;++field){game.step({field<3?confirm:0,0});request=game.takeOriginalOptionRequest();}
        need(request,"Alpha original title OPTION entry hook did not fire");
        const auto waiting=game.save();game.finishOriginalOptions();
        const auto pendingExit=game.save();restored.load(pendingExit);need(restored.save()==pendingExit,"Alpha pending native-menu exit state differs");
        bool returned=false;for(unsigned field=0;field<120&&!returned;++field){restored.step({});returned=restored.machine().Read16(0xff8000)==4;}
        need(returned,"Alpha original OPTION exit did not return to title");
    }
    need(!game.machine().cpu.interpreted&&!game.machine().soundCpu.interpreted&&!restored.machine().cpu.interpreted&&!restored.machine().soundCpu.interpreted,"Alpha core interpreted instructions");
    std::cout<<"ALPHA_NATIVE_PASS scalar_vectors=7680 flag_CCR_cases="<<flagCases<<" select_cases="<<selectCases<<" options_RAM_cases=1024 record_cases=64 record_bytes=160 record_file_rejections="<<recordRejected<<" natural_initialization_bgm_choices=2 state13=true legacy6=true palette_bytes=13312 palette_native=FCD10 source_opcodes_unchanged=true palette_reset_cold=true transactional_state_rejections="<<stateRejected<<" actual_title_controller_confirm_buttons=2 original_OPTION_entry_exit=true interpreted=0/0 private_diagnostic=true windows_runtime=false actual_music_pending=true\n";
    return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
