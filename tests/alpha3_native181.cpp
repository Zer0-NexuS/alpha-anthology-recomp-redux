// Private actual native Alpha3 core: original data vectors, persistence and
// normal title-controller handoff. Not Windows GPU/FPS/hardware acceptance.
#include "../src/native_game.h"
#include "../src/game_records.h"
#include <sodium.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cstring>
static void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
static std::vector<uint8_t> read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);need(bool(f),"Missing Alpha3 native fixture");return {std::istreambuf_iterator<char>(f),{}};}
static unsigned u32(const std::vector<uint8_t>& b,unsigned at){return unsigned(b[at])|unsigned(b[at+1])<<8|unsigned(b[at+2])<<16|unsigned(b[at+3])<<24;}
static void seal(std::vector<uint8_t>& b,unsigned version){for(unsigned i=0;i<4;++i){b[8+i]=version>>(8*i);b[12+i]=unsigned(b.size()-80)>>(8*i);}crypto_hash_sha256(b.data()+48,b.data()+80,b.size()-80);}
int main(int argc,char** argv)try{
    if(argc!=3||sodium_init()<0)return 2;const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
    auto assets=std::make_shared<alpha::Assets>(root/"build/runtime/alpha3");need(assets->isAlpha3(),"Requires original Alpha3 assets");
    alpha::NativeGame game(assets);auto& m=game.machine();
    const auto scalars=read(root/"cache/tests/alpha3_scalar_vectors181.bin");
    need(scalars.size()==12+14400*17&&!std::memcmp(scalars.data(),"A3NSCL01",8)&&u32(scalars,8)==14400,"Alpha3 scalar vector shape differs");
    for(unsigned row=0;row<14400;++row){
        const auto* v=scalars.data()+12+row*17;alpha::Alpha3Options settings;
        std::copy_n(v,7,settings.values.begin());settings.secondary=v[7];settings.apply(m);
        for(unsigned i=0;i<7;++i)need(m.Read8(settings.addresses[i])==v[8+i],"Alpha3 native selector differs from original source");
        need(m.Read8(0xff8099)==1&&m.Read8(0xff80ba)==1,"Alpha3 original default secondary/readiness differs");
    }
    const auto flags=read(root/"cache/tests/alpha3_extra_source_vectors181.bin");
    need(flags.size()==12+4352*4&&!std::memcmp(flags.data(),"A3NFLG01",8)&&u32(flags,8)==4352,"Alpha3 flag vector shape differs");
    unsigned flagCases=0;
    for(unsigned row=0;row<4352;++row){
        const auto* v=flags.data()+12+row*4;const unsigned reader=v[0],value=v[1],expected=v[2],pc=0x91ec4+reader*8,disp=(0xc1a5+reader/6)^1;
        for(unsigned ccr=0;ccr<32;++ccr){
            m.Write8(0xff8000+int16_t(disp),value);auto& c=m.cpu;c.a[5]=0xff8000;c.a[7]=0xff7000;
            c.flagC=ccr&1;c.flagV=ccr&2;c.flagZ=ccr&4;c.flagN=ccr&8;c.flagX=ccr&16;
            const auto d=c.d,a=c.a;c.CallGuest(pc);
            need(c.flagZ==!expected&&c.d==d&&c.a==a&&c.flagC==bool(ccr&1)&&c.flagV==bool(ccr&2)&&c.flagN==bool(ccr&8)&&c.flagX==bool(ccr&16),"Alpha3 native Extra flags/CCR differ");++flagCases;
        }
    }
    std::cout<<"ALPHA3_NATIVE_DATA_PASS scalar_vectors=14400 flag_CCR_cases="<<flagCases<<std::endl;
    for(unsigned seed=0;seed<1024;++seed){
        alpha::Alpha3Options settings;for(unsigned i=0;i<7;++i)settings.values[i]=(seed*17+i*29)%(settings.maximum[i]+1);
        settings.secondary=seed;for(unsigned i=0;i<8;++i)settings.secret[i]=uint8_t(seed*53+i*37);for(unsigned i=0;i<3;++i)settings.extra[i]=uint8_t(seed*17+i*29);
        settings.versus={uint8_t(seed&1),uint8_t(seed>>1&1)};const auto before=m.ram;settings.apply(m);settings.applyVersus(m);
        for(unsigned i=0;i<8;++i)need(m.Read8((0xff4172u+i)^1u)==settings.secret[i],"Alpha3 Secret native byte order differs");
        for(unsigned i=0;i<3;++i)need(m.Read8((0xff41a5u+i)^1u)==settings.extra[i],"Alpha3 Extra native byte order differs");
        need(m.Read8(0xff80ba)==!(settings.secret[4]&128)&&m.Read8(0xff4111)==settings.versus[0]&&m.Read8(0xff4110)==settings.versus[1],"Alpha3 derived secondary/versus differs");
        for(unsigned i=0;i<before.size();++i){bool allowed=i==0x8099||i==0x80ba||i==0x4110||i==0x4111;
            for(auto address:settings.addresses)allowed|=i==(address&65535);for(unsigned n=0;n<8;++n)allowed|=i==((0x4172u+n)^1u);for(unsigned n=0;n<3;++n)allowed|=i==((0x41a5u+n)^1u);
            need(allowed||before[i]==m.ram[i],"Alpha3 settings changed unrelated native RAM");}
    }
    unsigned recordCases=0;
    for(unsigned seed=0;seed<32;++seed)for(unsigned clear=0;clear<2;++clear){
        for(unsigned i=0;i<2784;++i)m.Write8(0xff23c4+(i^1),uint8_t(seed*53+i*37));
        auto records=alpha::GameRecords::capture(m);need(records.valid()&&records.bytes.size()==2784&&records.rows()==174,"Alpha3 canonical native record capture differs");
        m.Write8(0xff80e8,clear);std::array<uint8_t,174> marks;
        for(unsigned row=0;row<174;++row){marks[row]=uint8_t(seed*29+row);m.Write8(0xff23c4+row*16+(12^1),marks[row]);}
        const auto before=m.ram;records.restore(m);
        need(alpha::GameRecords::capture(m)==records,"Alpha3 record restoration differs");
        for(unsigned row=0;row<174;++row)need(m.Read8(0xff23c4+row*16+(12^1))==(clear?0:marks[row]),"Alpha3 original record mark policy differs");
        for(unsigned i=0;i<before.size();++i)need(m.ram[i]==before[i]||(i>=0x23c4&&i<0x2ea4),"Alpha3 record restore changed unrelated RAM");
        need(alpha::GameRecords::decode(records.encode(assets->identity),assets->identity)==records,"Alpha3 record file roundtrip differs");++recordCases;
    }
    alpha::Alpha3Options settings;settings.secret[0]=3;settings.secret[4]=128;game.alpha3Options(settings);game.reset(0);game.machine().drawing=false;
    for(unsigned f=0;f<600&&!game.recordsReady();++f)game.step({});
    std::cout<<"ALPHA3_INIT_TRACE ready="<<game.recordsReady()<<" secondary="<<unsigned(game.machine().Read8(0xff80ba))<<" secret4="<<unsigned(game.machine().Read8(0xff4177))<<" mode="<<game.machine().Read16(0xff8000)<<" cursor="<<unsigned(game.machine().Read8(assets->modeCursor()))<<" pc="<<std::hex<<game.machine().cpu.pc<<std::dec<<std::endl;
    need(game.recordsReady()&&game.machine().Read8(0xff80ba)==0,"Alpha3 natural settings initialization failed");
    for(unsigned i=0;i<8;++i)need(game.machine().Read8((0xff4172u+i)^1u)==settings.secret[i],"Alpha3 natural initialization lost Secret data");
    const auto empty=game.save();need(empty[8]==14,"Alpha3 snapshot version differs");alpha::NativeGame restored(assets);restored.load(empty);need(restored.save()==empty,"Alpha3 state14 exact restoration differs");
    constexpr size_t ownSettings=7+3+2+1+1,paletteMetadata=8+2+8;
    auto legacy=empty;legacy.resize(legacy.size()-paletteMetadata);legacy.erase(legacy.end()-ownSettings-1,legacy.end()-1);seal(legacy,6);
    restored.load(legacy);need(restored.save()==empty&&restored.alpha3Options()==settings,"Alpha3 legacy6 conversion differs");
    const auto original=assets->rom.program;std::vector<uint8_t> colors(original.begin()+0x1515f0,original.begin()+0x1515f0+0x6940);colors[66]^=1;
    game.alpha3Palettes(colors);const auto colored=game.save();restored.load(colored);need(restored.save()==colored,"Alpha3 palette cold state restoration differs");
    need(assets->rom.program==original&&assets->rom.opcodes==original,"Alpha3 palette changed shared source/opcodes");restored.reset(0);
    for(unsigned i=0;i<colors.size();++i)need(restored.machine().Read8(0x1515f0+i)==colors[i],"Alpha3 reset lost own palette/offset table");
    restored.load(colored);unsigned rejected=0;
    for(unsigned kind=0;kind<11;++kind){auto bad=colored;const size_t paletteHeader=bad.size()-colors.size()-paletteMetadata,settingsAt=paletteHeader-1-ownSettings;
        if(kind==0){bad.pop_back();seal(bad,14);}if(kind==1)seal(bad,13);if(kind==2)bad.back()^=1;
        if(kind==3){bad[bad.size()-10]=2;seal(bad,14);}if(kind==4){bad[bad.size()-9]=2;seal(bad,14);}
        if(kind==5){bad[settingsAt]=8;seal(bad,14);}if(kind==6){bad[settingsAt+10]=2;seal(bad,14);}if(kind==7){bad[settingsAt+13]=2;seal(bad,14);}
        if(kind==8){bad[paletteHeader+8]^=1;seal(bad,14);}if(kind==9){bad[settingsAt-12]=255;seal(bad,14);}if(kind==10){std::fill_n(bad.begin()+paletteHeader,8,0);seal(bad,14);}
        bool caught=false;try{restored.load(bad);}catch(const std::exception&){caught=true;}
        need(caught&&restored.save()==colored,"Invalid Alpha3 snapshot changed active game");++rejected;
    }
    std::cout<<"ALPHA3_NATIVE_STATE_PASS version14=true legacy6=true palette_bytes=26944 offset_header_immutable=true rejected="<<rejected<<std::endl;
    for(unsigned confirm:{0x10u,0x80u}){
        game.alpha3Options({});game.reset(0);game.machine().drawing=false;
        for(unsigned f=0;f<610;++f){game.step({f>=360&&f<363?0x400u:f>=410&&f<573&&(f-410)%40<3?1u:0,0});
            need(!game.takeOriginalOptionRequest(),"Alpha3 OPTION requested before controller selection");
            if(f%30==0)std::cout<<"ALPHA3_TITLE_TRACE field="<<f<<" mode="<<game.machine().Read16(0xff8000)<<" cursor="<<unsigned(game.machine().Read8(assets->modeCursor()))<<std::endl;}
        need(game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5,"Alpha3 original controller navigation did not reach OPTION");
        bool requested=false;for(unsigned f=0;f<120&&!requested;++f){game.step({f<3?confirm:0,0});requested=game.takeOriginalOptionRequest();}
        need(requested,"Alpha3 original OPTION handoff did not fire");const auto waiting=game.save();restored.load(waiting);need(restored.save()==waiting,"Alpha3 waiting menu state differs");
        restored.finishOriginalOptions();const auto exiting=restored.save();game.load(exiting);need(game.save()==exiting,"Alpha3 pending exit state differs");
        bool returned=false;for(unsigned f=0;f<600&&!returned;++f){game.step({});const auto state=game.save();returned=!state[state.size()-9]&&game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5;}
        need(returned,"Alpha3 original Exit did not return to OPTION title selection");
        need(!game.takeOriginalOptionRequest(),"Alpha3 original Exit immediately reopened OPTION");
    }
    need(!game.machine().cpu.interpreted&&!game.machine().soundCpu.interpreted&&!restored.machine().cpu.interpreted&&!restored.machine().soundCpu.interpreted,"Alpha3 interpreted instructions");
    std::cout<<"ALPHA3_NATIVE_PASS scalar_vectors=14400 flag_CCR_cases="<<flagCases<<" native_settings_cases=1024 record_cases="<<recordCases<<" state14=true legacy6=true palette_bytes=26944 state_rejections="<<rejected<<" actual_title_confirm_buttons=2 original_OPTION_entry_exit=true interpreted=0/0 private_diagnostic=true windows_runtime=false\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
