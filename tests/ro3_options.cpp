#include "../src/native_game.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <sodium.h>

using alpha::GameOptions;
void need(bool value,const char *why){if(!value)throw std::runtime_error(why);}
std::vector<uint8_t> read(const std::filesystem::path &p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Missing fixture");return {std::istreambuf_iterator<char>(f),{}};}
void picture(alpha::NativeGame &g,const std::filesystem::path &p){std::ofstream out(p,std::ios::binary);out<<"P6\n384 224\n255\n";for(unsigned i=0;i<384*224;++i){auto c=g.machine().Picture()[i];char rgb[]={char(c),char(c>>8),char(c>>16)};out.write(rgb,3);}}
int main(int argc,char **argv)try{
    if(argc!=5)return 2;auto assets=std::make_shared<alpha::Assets>(argv[1]);auto legacy=read(argv[2]);
    std::filesystem::path output=argv[4];std::filesystem::create_directories(output);
    alpha::NativeGame game(assets);game.load(legacy);auto migrated=game.save();
    need(migrated[8]==6&&migrated.size()==legacy.size()+12+8+0xB0000+1,"Legacy migration shape");
    need(std::equal(legacy.begin()+80,legacy.end(),migrated.begin()+80),"Legacy migration changed machine state");
    need(game.options()==GameOptions{},"Legacy options defaults");
    std::cout<<"Legacy PA001 snapshot migration: payload preserved exactly.\n";
    GameOptions max;max.values=GameOptions::maximum;game.options(max);game.reset(0);
    for(unsigned n=0;n<121;++n)game.step({n>=90&&n<94?0x400u:0,0});
    need(game.machine().Read16(0xFF8000)==4,"Mode menu not reached");
    constexpr uint32_t fields[]={0xFF80A1,0xFF80A0,0xFF80A3,0xFF80A2,0xFF80DF,0xFF80DE,0xFF80A5,0xFF4111,0xFF4110,0xFF41A4,0xFF41A7,0xFF41A6};
    for(unsigned n=0;n<12;++n)need(game.machine().Read8(fields[n])==max.values[n],"Native option copy mismatch");
    auto state=game.save();alpha::NativeGame cold(assets);cold.load(state);need(cold.save()==state&&cold.options()==max,"Options snapshot cold restore");
    need(GameOptions::decode(max.encode())==max,"Options file round trip");
    auto bad=state;bad[bad.size()-2]=0x80;crypto_hash_sha256(bad.data()+48,bad.data()+80,bad.size()-80);
    bool rejectedOptions=false;try{cold.load(bad);}catch(const std::exception&){rejectedOptions=true;}
    need(rejectedOptions&&cold.save()==state,"Invalid authenticated option snapshot changed current state");
    for(auto text:{std::string("wrong"),max.encode()+"junk",std::string(4097,'0')}){bool rejected=false;try{GameOptions::decode(text);}catch(const std::exception&){rejected=true;}need(rejected,"Invalid option file accepted");}
    std::cout<<"Mode-menu copy: 12/12 fields; settings file, cold snapshot and three invalid-file cases passed.\n";
    // Assert the actual recovered instruction operands before executing all
    // seventeen readers. Expected addresses do not come from the native adapter.
    constexpr uint16_t displacements[]={0xC1A4,0xC1A7,0xC1A6};unsigned reader=0,cases=0;
    auto &m=game.machine();auto &c=m.cpu;
    for(unsigned group=0;group<3;++group)for(unsigned bit=0;bit<(group==2?5:6);++bit,++reader){
        uint32_t pc=0x91EC4+reader*8;
        const uint8_t expected[]={0x08,0x2D,0,uint8_t(bit),uint8_t(displacements[group]>>8),uint8_t(displacements[group]),0x4E,0x75};
        need(std::equal(expected,expected+8,assets->rom.program.begin()+pc),"Secret-reader source operands changed");
        for(unsigned byte=0;byte<256;++byte)for(unsigned flags=0;flags<32;++flags){
            m.Write8(0xFF8000+int16_t(displacements[group]),byte);c.a[5]=0xFF8000;c.a[7]=0xFF7000;
            c.flagC=flags&1;c.flagV=flags&2;c.flagZ=flags&4;c.flagN=flags&8;c.flagX=flags&16;
            c.CallGuest(pc);
            need(c.flagZ==!(byte&(1u<<bit)),"Secret option reader returned wrong bit");
            need(c.flagC==bool(flags&1)&&c.flagV==bool(flags&2)&&c.flagN==bool(flags&8)&&c.flagX==bool(flags&16)&&c.a[7]==0xFF7000,"Secret reader clobbered state");++cases;
        }
    }
    need(!c.interpreted,"Secret reader interpreted game code");
    std::cout<<"Original secret readers: "<<reader<<"/17; "<<cases<<" native executions passed, including all 256 byte values and 32 initial CCR patterns.\n";
    std::map<unsigned,rhk::net::Pads> inputs;std::ifstream script(argv[3]);std::string line;
    while(std::getline(script,line)){if(line.empty()||line[0]=='#')continue;std::istringstream row(line);unsigned n;uint64_t p1,p2;if(row>>n>>std::hex>>p1>>p2)inputs[n]={p1,p2};}
    struct Result{std::string name;unsigned clock=0,hp=0,gauge=0;};std::vector<Result> results;
    for(unsigned variant=0;variant<6;++variant){
        alpha::NativeGame run(assets);GameOptions rules;const char *name="default";
        if(variant==1){name="timer_fast";rules.values[2]=3;}
        if(variant==2){name="timer_infinite";rules.values[2]=4;}
        if(variant==3){name="speed_normal";rules.values[3]=0;}
        if(variant==4){name="damage_max";rules.values[1]=3;}
        if(variant==5){name="gauge_zero";rules.values[9]=0x10;}
        run.options(rules);rhk::net::Pads pads;
        for(unsigned tick=0;tick<3000;++tick){if(auto i=inputs.find(tick);i!=inputs.end())pads=i->second;run.step(pads);
            if(tick==2200){auto &board=run.machine();std::cout<<name<<" tick2200 clock="<<unsigned(board.Read8(0xFF8108))<<" hp="<<board.Read16(0xFF8450)<<" sp="<<board.Read16(0xFF851E)<<std::endl;}
        }
        auto &board=run.machine();need(!board.cpu.interpreted&&!board.soundCpu.interpreted,"Variant interpreted game code");
        results.push_back({name,unsigned(board.Read8(0xFF8108)),board.Read16(0xFF8450),board.Read16(0xFF851E)});
        picture(run,output/(std::string(name)+".ppm"));
        std::cout<<name<<" tick3000 clock="<<results.back().clock<<" hp="<<results.back().hp<<" sp="<<results.back().gauge<<std::endl;
    }
    need(results[1].clock<results[0].clock,"Fast timer has no effect");
    need(results[2].clock==99,"Infinite timer decremented");
    need(results[4].hp<results[0].hp,"Maximum damage did not affect the captured fight");
    need(results[5].gauge<results[0].gauge,"Level-zero start did not affect super gauge");
    std::cout<<"Legacy PA001 structural migration and six 3000-tick configured-game traces passed. Default gameplay now uses the corrected private console RAM; its old PA001 sequence is not an oracle. Further move-level secret-option and mode coverage remains required.\n";
    return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<"\n";return 3;}
