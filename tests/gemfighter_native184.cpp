// Own original Gem data against the production native machine and title path.
#include "../src/native_game.h"
#include "../src/game_records.h"
#include <sodium.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
static void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
static std::vector<uint8_t> read(const std::filesystem::path&p){std::ifstream f(p,std::ios::binary);need(bool(f),"Missing Gem native fixture");return {std::istreambuf_iterator<char>(f),{}};}
static uint32_t u32(const uint8_t*p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
static void seal(std::vector<uint8_t>&b,unsigned version){for(unsigned i=0;i<4;i++){b[8+i]=version>>(8*i);b[12+i]=unsigned(b.size()-80)>>(8*i);}crypto_hash_sha256(b.data()+48,b.data()+80,b.size()-80);}
int main(int argc,char**argv)try{
    if(argc!=3||sodium_init()<0)return 2;
    const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
    auto assets=std::make_shared<alpha::Assets>(root/"build/runtime/gemfighter");need(assets->gemfighter,"Requires own Gem Fighter data");
    alpha::NativeGame game(assets);auto&m=game.machine();const auto program=assets->rom.program;
    const auto scalar=read(root/"cache/tests/gemfighter_scalar_vectors184.bin");need(scalar.size()==12+4800*12&&!std::memcmp(scalar.data(),"GEMSCL01",8),"Gem scalar vector shape differs");
    for(unsigned row=0;row<4800;row++){auto*v=scalar.data()+12+row*12;alpha::GemFighterOptions value;std::copy_n(v,6,value.values.begin());value.apply(m);for(unsigned i=0;i<6;i++)need(m.Read8(value.addresses[i])==v[6+i],"Gem scalar differs from original executed copy");}
    const auto secrets=read(root/"cache/tests/gemfighter_secret_vectors184.bin");need(secrets.size()==12+128*22&&!std::memcmp(secrets.data(),"GEMSEC01",8),"Gem Secret vector shape differs");
    for(unsigned row=0;row<128;row++){
        auto*v=secrets.data()+12+row*22;alpha::GemFighterOptions value;std::copy_n(v,8,value.secret.begin());std::copy_n(v+8,3,value.extra.begin());value.apply(m);
        for(unsigned i=0;i<8;i++)need(m.Read8((0xff5462u+i)^1u)==v[11+i],"Gem Secret differs from original copy");for(unsigned i=0;i<3;i++)need(m.Read8((0xff548fu+i)^1u)==v[19+i],"Gem Extra copy differs");
    }
    const auto extended=read(root/"cache/tests/gemfighter_extended_vectors184.bin");need(extended.size()==12+256*18&&!std::memcmp(extended.data(),"GEMEXT01",8),"Gem raw word/mode vector shape differs");
    for(unsigned row=0;row<256;row++){
        auto*v=extended.data()+12+row*18;alpha::GemFighterOptions value;value.playerWords={u32(v),u32(v+4)};value.nativeMode=v[8];value.apply(m);
        for(unsigned i=0;i<8;i++)need(m.Read8((0xff546cu+i)^1u)==v[9+i],"Gem raw32bit source word differs");need(m.Read8(0xff548c)==v[17],"Gem raw mode source byte differs");
    }
    for(unsigned first=0;first<2;first++)for(unsigned second=0;second<2;second++){alpha::GemFighterOptions value;value.versus={uint8_t(first),uint8_t(second)};value.applyVersus(m);need(m.Read8(0xff5411)==first&&m.Read8(0xff5410)==second,"Gem versus copy differs");}
    const auto flags=read(root/"cache/tests/gemfighter_extra_vectors184.bin");need(flags.size()==12+5376*4&&!std::memcmp(flags.data(),"GEMFLG01",8),"Gem flag vector shape differs");unsigned flagCases=0;
    for(unsigned row=0;row<5376;row++){
        auto*v=flags.data()+12+row*4;unsigned reader=v[0],pc=0x58e5a+reader*8,disp=(0xd48f+reader/7)^1;
        for(unsigned ccr=0;ccr<32;ccr++){
            m.Write8(0xff8000+int16_t(disp),v[1]);auto&c=m.cpu;c.a[5]=0xff8000;c.a[7]=0xff7000;c.flagC=ccr&1;c.flagV=ccr&2;c.flagZ=ccr&4;c.flagN=ccr&8;c.flagX=ccr&16;
            std::array<uint32_t,8>d,a;std::copy_n(c.d,8,d.begin());std::copy_n(c.a,8,a.begin());c.CallGuest(pc);
            need(c.flagZ==!v[2]&&std::equal(d.begin(),d.end(),c.d)&&std::equal(a.begin(),a.end(),c.a)&&c.flagC==bool(ccr&1)&&c.flagV==bool(ccr&2)&&c.flagN==bool(ccr&8)&&c.flagX==bool(ccr&16),"Gem native flag reader/CCR differs");flagCases++;
        }
    }
    const auto exports=read(root/"cache/tests/gemfighter_record_vectors184.bin");need(exports.size()==12+64*320&&!std::memcmp(exports.data(),"GEMREC01",8),"Gem export vector shape differs");
    for(unsigned row=0;row<64;row++){
        auto*v=exports.data()+12+row*320;for(unsigned group=0;group<2;group++)for(unsigned n=0;n<80;n++)m.Write8(0xfff23c+group*96+(n^1),v[group*80+n]);
        const auto records=alpha::GameRecords::capture(m,false,false,false,true);need(records.valid()&&records.bytes.size()==160&&std::equal(records.bytes.begin(),records.bytes.end(),v+160),"Gem record export differs from original source");
        need(alpha::GameRecords::decode(records.encode(assets->identity),assets->identity,false,false,false,true)==records,"Gem identity-bound record file differs");
    }
    const auto imports=read(root/"cache/tests/gemfighter_record_import_vectors184.bin");need(imports.size()==12+64*352&&!std::memcmp(imports.data(),"GEMRIM01",8),"Gem import vector shape differs");
    for(unsigned row=0;row<64;row++){
        auto*v=imports.data()+12+row*352;alpha::GameRecords records;records.gemfighter=true;records.bytes.assign(v,v+160);for(unsigned n=0;n<192;n++)m.Write8(0xfff23c+n,0xa5);const auto before=m.ram;records.restore(m);
        for(unsigned n=0;n<192;n++)need(m.Read8(0xfff23c+(n^1))==v[160+n],"Gem original import/gap clearing differs");
        for(unsigned n=0;n<m.ram.size();n++)need((n>=0xf23c&&n<0xf2fc)||m.ram[n]==before[n],"Gem import changed unrelated RAM");
    }
    const auto palettes=read(root/"cache/tests/gemfighter_palette_vectors184.bin");need(palettes.size()==12+128*(384+7680)&&!std::memcmp(palettes.data(),"GEMPAL01",8),"Gem palette vector shape differs");
    for(unsigned row=0;row<128;row++){
        auto*v=palettes.data()+12+row*(384+7680)+384;std::vector<uint8_t> colors(7680);for(unsigned n=0;n<7680;n++)colors[n]=v[n^1];game.gemfighterPalettes(colors);
        for(unsigned n=0;n<7680;n++)need(m.Read8(0x172680+n)==colors[n],"Gem original palette import differs");
    }
    need(assets->rom.program==program&&assets->rom.opcodes==program,"Gem palette changed shared program/opcodes");
    std::cout<<"GEM_NATIVE_DATA_PASS scalar=4800 secret=128 extended=256 versus=4 flag_CCR="<<flagCases<<" export=64 import=64 palette=128 unrelated_RAM_and_program_preserved=true"<<std::endl;
    alpha::GemFighterOptions value;value.values[0]=6;game.gemfighterOptions(value);game.reset(0);game.machine().drawing=false;
    for(unsigned f=0;f<600;f++)game.step({});need(game.recordsReady()&&game.machine().Read8(0xff8121)==6,"Gem natural original settings initialization failed");
    const auto colored=game.save();need(colored[8]==18,"Gem snapshot version differs");alpha::NativeGame restored(assets);restored.load(colored);need(restored.save()==colored,"Gem state18 exact restoration differs");
    constexpr size_t scrollPageBytes=2,fields=21,metadata=18+scrollPageBytes,colors=7680;
    const size_t paletteAt=colored.size()-colors-metadata,settingsAt=paletteAt-1-fields;
    unsigned rejected=0;
    for(unsigned kind=0;kind<13;kind++){
        auto bad=colored;
        if(kind==0)bad.pop_back();if(kind==1)seal(bad,16);if(kind==2)bad.back()^=1;if(kind==3)bad[settingsAt]=8;if(kind==4)bad[settingsAt+9]=2;if(kind==5)bad[settingsAt+20]=2;
        if(kind==6)bad[paletteAt-1]=2;if(kind==7)bad[paletteAt+8+colors]=2;if(kind==8)bad[paletteAt+8+colors+1]=2;if(kind==9)bad[paletteAt+8+31]^=1;if(kind==10)bad[16]^=1;if(kind==11)bad.push_back(0);
        if(kind==12)bad.back()=0xff;
        if(kind!=1&&kind!=2)seal(bad,18);bool caught=false;try{restored.load(bad);}catch(const std::exception&){caught=true;}need(caught&&restored.save()==colored,"Rejected Gem snapshot changed active game");rejected++;
    }
    auto prior=colored;prior.resize(prior.size()-scrollPageBytes);seal(prior,17);restored.load(prior);
    need(restored.gemfighterOptions()==game.gemfighterOptions()&&restored.machine().ram==game.machine().ram,
         "Gem legacy17 recovery changed original RAM/settings");
    // Construct an exact older-layout state: only the documented new typed
    // and palette/menu fields are removed; all original machine bytes remain.
    game.gemfighterPalettes(std::vector<uint8_t>(program.begin()+0x172680,program.begin()+0x174480));
    auto modern=game.save();auto legacy=modern;legacy.resize(paletteAt);legacy.erase(legacy.end()-fields-1,legacy.end()-1);seal(legacy,6);restored.load(legacy);
    need(restored.gemfighterOptions()==value&&restored.machine().ram==game.machine().ram,"Gem legacy6 typed recovery changed original RAM/settings");
    std::cout<<"GEM_NATIVE_STATE_PASS version18=true legacy17=true legacy6=true palette_bytes=7680 rejected="<<rejected<<std::endl;
    // Original14C0/14E2 masks confirm to0300 (Punch/Kick);14D6/14EE
    // separately adds Start8000. Special0400 is not title confirmation.
    for(unsigned confirm:{0x10u,0x20u,0x400u}){
        game.gemfighterOptions({});game.reset(0);game.machine().drawing=false;
        for(unsigned f=0;f<610;f++){
            const bool start=f>=360&&f<363,nav=(f>=410&&f<413)||(f>=450&&f<453)||(f>=490&&f<493);
            game.step({start?0x400u:nav?1u:0u,0});need(!game.takeOriginalOptionRequest(),"Gem OPTION requested before confirmation");
            if(f%30==0)std::cout<<"GEM_TITLE_TRACE field="<<f<<" mode="<<game.machine().Read16(0xff8000)<<" cursor="<<unsigned(game.machine().Read8(assets->modeCursor()))<<std::endl;
        }
        need(game.machine().Read8(assets->modeCursor())==5,"Gem controller navigation did not reach its own OPTION");
        bool requested=false;for(unsigned f=0;f<120&&!requested;f++){game.step({f<3?confirm:0,0});requested=game.takeOriginalOptionRequest();}need(requested,"Gem original title OPTION did not request its own menu");
        const auto waiting=game.save();restored.load(waiting);need(restored.save()==waiting,"Gem waiting state restore differs");restored.finishOriginalOptions();game.load(restored.save());
        for(unsigned f=0;f<180;f++)game.step({});
        const auto done=game.save();need(done[done.size()-9-scrollPageBytes]==0&&done[done.size()-10-scrollPageBytes]==0&&game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5&&!game.takeOriginalOptionRequest(),"Gem original Exit did not finish its pending task and retain title OPTION");
        // A retained cursor alone could hide a parked game. Require ordinary
        // controller navigation after the original native Exit continuation.
        for(unsigned f=0;f<33;f++)game.step({f<3?1u:0u,0});need(game.machine().Read8(assets->modeCursor())==6,"Gem title was not controllable after Exit");
        for(unsigned f=0;f<33;f++)game.step({f<3?2u:0u,0});need(game.machine().Read8(assets->modeCursor())==5,"Gem title return navigation did not restore OPTION");
        std::cout<<"GEM_TITLE_RETURN_CONTROLLER confirm="<<confirm<<" pending_flags_cleared=true navigation=5_6_5"<<std::endl;
    }
    need(!game.machine().cpu.interpreted&&!game.machine().soundCpu.interpreted&&!restored.machine().cpu.interpreted&&!restored.machine().soundCpu.interpreted,"Gem interpreted instructions");
    std::cout<<"GEM_NATIVE_PASS original_OPTION_controller_entry_exit=true confirm_buttons=Punch_Kick_Start no_cursor_RAM_assists=true data_cases_source_bound=true state18_legacy17_legacy6=true interpreted=0/0 frontend=false Windows_runtime=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
