// Private Alpha2 game/settings/palette/state and original title OPTION checks.
#include "../src/native_game.h"
#include "native_options/original_save.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <cstring>
static void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
static std::vector<uint8_t> read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);need(bool(f),"Missing Alpha2 native fixture");return {std::istreambuf_iterator<char>(f),{}};}
static void seal(std::vector<uint8_t>& b,unsigned v){for(unsigned i=0;i<4;++i){b[8+i]=v>>(i*8);b[12+i]=unsigned(b.size()-80)>>(i*8);}crypto_hash_sha256(b.data()+48,b.data()+80,b.size()-80);}
int main(int argc,char** argv)try{
    if(argc!=3||sodium_init()<0)return 2;
    const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
    auto assets=std::make_shared<alpha::Assets>(root/"build/runtime/alpha2");need(assets->alpha2,"Alpha2 required");
    alpha::NativeGame game(assets);alpha::Alpha2Options options;options.secret={3,17,29,43,61,83,109,137};options.extra={53,73,197};options.versus={1,1};
    auto& machine=game.machine();
    const auto optionVectors=read(root/"cache/tests/alpha2_option_vectors156.bin");
    need(optionVectors.size()==115200,"Alpha2 original scalar/flag vector layout differs");
    size_t optionAt=0;
    for(unsigned row=0;row<4800;++row){alpha::Alpha2Options value;for(auto& n:value.values)n=optionVectors[optionAt++];value.apply(machine);
        for(unsigned i=0;i<6;++i)need(machine.Read8(alpha::Alpha2Options::addresses[i])==optionVectors[optionAt++],"Alpha2 scalar differs from original source vector");
        need(machine.Read8(0xff8099)==optionVectors[optionAt++],"Alpha2 original readiness flag differs");}
    unsigned flagCases=0;
    for(unsigned row=0;row<3840;++row){
        const unsigned reader=optionVectors[optionAt++],byte=optionVectors[optionAt++];
        unsigned expected=0;for(unsigned i=0;i<4;++i)expected|=unsigned(optionVectors[optionAt++])<<(8*i);
        const unsigned bit=reader<8?reader:reader-8,disp=reader<8?0xd754:0xd757,pc=0x72bbau+8*reader;
        const uint8_t code[]{0x08,0x2d,0,uint8_t(bit),uint8_t(disp>>8),uint8_t(disp),0x4e,0x75};
        need(std::equal(code,code+8,assets->rom.program.begin()+pc),"Alpha2 native flag reader fingerprint differs");
        for(unsigned flags=0;flags<32;++flags){
            machine.Write8(0xff8000+int16_t(disp),byte);auto& cpu=machine.cpu;cpu.a[5]=0xff8000;cpu.a[7]=0xff7000;
            cpu.flagC=flags&1;cpu.flagV=flags&2;cpu.flagZ=flags&4;cpu.flagN=flags&8;cpu.flagX=flags&16;
            const auto d=cpu.d,a=cpu.a;cpu.CallGuest(pc);
            need(cpu.flagZ==!expected&&cpu.d==d&&cpu.a==a&&cpu.flagC==bool(flags&1)&&cpu.flagV==bool(flags&2)&&cpu.flagN==bool(flags&8)&&cpu.flagX==bool(flags&16),"Alpha2 native flag result differs from original source or changes unrelated registers");++flagCases;
        }
    }
    unsigned inputCases=0;
    for(unsigned byte=0;byte<256;++byte)for(unsigned selected=0;selected<4;++selected){
        machine.players[0]=selected&1?0x800:0;machine.players[1]=selected&2?0x800:0;
        machine.Write8(0xff8062,byte);machine.Write16(0xff8058,0x1234);machine.Write16(0xff805c,0x5678);
        machine.cpu.a[5]=0xff8000;machine.cpu.a[7]=0xff7000;
        machine.cpu.CallGuest(0x994);machine.cpu.CallGuest(0x9b0);
        need(machine.Read16(0xff849a)==(0x1234u|(selected&1?0x8000:0)),"Alpha2 original Select bridge lost P1 attack bits or read unrelated input flags");
        need(machine.Read16(0xff889a)==(0x5678u|(selected&2?0x8000:0)),"Alpha2 original Select bridge lost P2 attack bits or read unrelated input flags");
        inputCases+=2;
    }
    for(unsigned seed=0;seed<1024;++seed){
        for(unsigned i=0;i<8;++i)options.secret[i]=uint8_t(seed*53+i*37);
        options.extra={uint8_t(seed*17),uint8_t(seed&127),uint8_t(seed*29)};
        const auto before=machine.ram;options.apply(machine);options.applyVersus(machine);
        for(unsigned i=0;i<8;++i)need(machine.Read8((0xff5732u+i)^1u)==options.secret[i],"Alpha2 Secret game byte lane differs");
        for(unsigned i=0;i<3;++i)need(machine.Read8((0xff5755u+i)^1u)==options.extra[i],"Alpha2 Extra game byte lane differs");
        for(unsigned i=0;i<before.size();++i){bool allowed=i==0x8099||(i>=0x5732&&i<0x573a)||i==0x5754||i==0x5756||i==0x5757||i==0x56e0||i==0x56e1;
            for(auto address:alpha::Alpha2Options::addresses)allowed|=i==(address&65535);
            need(allowed||before[i]==machine.ram[i],"Alpha2 settings changed unrelated game RAM");}
    }
    options={};options.secret[0]=3;game.alpha2Options(options);game.reset(0);game.machine().drawing=false;
    for(unsigned n=0;n<120;++n)game.step({});need(game.recordsReady(),"Alpha2 natural initialization did not finish");
    for(unsigned i=0;i<8;++i)need(game.machine().Read8((0xff5732u+i)^1u)==options.secret[i],"Alpha2 initialization lost native Secret grid");
    const auto empty=game.save();need(empty[8]==11,"Alpha2 native state version differs");
    alpha::NativeGame restored(assets);restored.load(empty);need(restored.save()==empty&&restored.alpha2Options()==options,"Alpha2 complete state did not restore");
    auto legacy=empty;legacy.resize(legacy.size()-18);seal(legacy,7);restored.load(legacy);need(restored.save()==empty&&restored.alpha2Options()==options,"Alpha2 legacy7 did not derive native Secret grid");
    legacy.erase(legacy.end()-13,legacy.end()-1);seal(legacy,6);restored.load(legacy);need(restored.save()==empty,"Alpha2 legacy6 restoration differs");
    const auto colors=read(root/"evidence/alpha2176/Alpha2_Imported_Palettes.bin");need(colors.size()==23040,"Alpha2 palette fixture size differs");
    const auto originalProgram=assets->rom.program;game.alpha2Palettes(colors);
    for(unsigned i=0;i<colors.size();++i)need(game.machine().Read8(0x1ca740+i)==colors[i],"Alpha2 palette data view differs");
    need(assets->rom.program==originalProgram&&assets->rom.opcodes==originalProgram,"Alpha2 palette edit changed shared source or opcode view");
    const auto colored=game.save();restored.load(colored);need(restored.save()==colored,"Alpha2 palette cold game restoration differs");
    auto different=colors;different[0]^=1;restored.alpha2Palettes(different);need(restored.machine().Read8(0x1ca740)!=colors[0],"Alpha2 palette negative control did not differ");
    restored.load(colored);restored.reset(0);for(unsigned i=0;i<colors.size();++i)need(restored.machine().Read8(0x1ca740+i)==colors[i],"Alpha2 reset lost own palette data");
    unsigned rejected=0;restored.load(colored);
    for(unsigned kind=0;kind<5;++kind){auto bad=colored;
        if(kind==0){bad.pop_back();seal(bad,11);}if(kind==1)seal(bad,10);if(kind==2)bad.back()^=1;
        if(kind==3){bad[bad.size()-10]=2;seal(bad,11);}if(kind==4){bad[bad.size()-9]=2;seal(bad,11);}
        bool caught=false;try{restored.load(bad);}catch(const std::exception&){caught=true;}
        need(caught&&restored.save()==colored,"Malformed Alpha2 native state changed active game");rejected++;
    }
    game.reset(0);game.machine().drawing=false;bool request=false;
    for(unsigned f=0;f<610;++f){const uint64_t pad=f>=360&&f<363?0x400:f>=410&&f<573&&(f-410)%40<3?1:0;game.step({pad,0});need(!game.takeOriginalOptionRequest(),"Alpha2 requested original OPTION before selection");}
    need(game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5,"Alpha2 original title navigation failed");
    for(unsigned f=0;f<120&&!request;++f){game.step({f<3?0x10u:0,0});request=game.takeOriginalOptionRequest();}
    need(request,"Alpha2 original OPTION entry hook did not fire");
    const auto waiting=game.save();game.finishOriginalOptions();bool returned=false;
    for(unsigned f=0;f<120&&!returned;++f){game.step({});returned=game.machine().Read16(0xff8000)==4;}
    need(returned,"Alpha2 original OPTION exit did not resume title");
    game.reset(0);game.machine().drawing=false;
    for(unsigned f=0;f<610;++f){const uint64_t pad=f>=360&&f<363?0x400:f>=410&&f<573&&(f-410)%40<3?1:0;game.step({pad,0});game.takeOriginalOptionRequest();}
    bool comboRequest=false;
    for(unsigned f=0;f<120&&!comboRequest;++f){game.step({f<3?0x80u:0,0});comboRequest=game.takeOriginalOptionRequest();}
    need(comboRequest,"Alpha2 original light-kick input could not confirm title OPTION");
    need(!game.machine().cpu.interpreted&&!game.machine().soundCpu.interpreted,"Alpha2 native options interpreted code");
    std::cout<<"ALPHA2_NATIVE_GAME_PASS original_scalar_vectors=4800 native_flag_cases="<<flagCases<<" settings_RAM_vectors=1024 secret_bytes=8 extra_bytes=3 unrelated_RAM_exact=true natural_initialization=true complete_state11=true legacy_state7_6=true palette_bytes=23040 own_palette_address=1CA740 opcode_source_unchanged=true palette_state_reset_exact=true native_select_cases="<<inputCases<<" both_players_attacks_preserved=true invalid_states_transactional="<<rejected<<" original_title_controller_route=true original_OPTION_entry_exit=true interpreted=0/0 private_diagnostic=true windows_runtime_verified=false\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
