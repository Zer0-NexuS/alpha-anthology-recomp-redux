// Gold host boundary: distinct immutable dispatch, cold saves, real match replay.
#include "../src/native_game.h"
#include "../src/game_records.h"
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <sodium.h>
void need(bool ok,const char *why){if(!ok)throw std::runtime_error(why);}
void records(alpha::NativeGame &game,const char *path){
    std::ifstream f(path,std::ios::binary);std::vector<uint8_t> data{std::istreambuf_iterator<char>(f),{}};
    need(data.size()==12+16*(386*3+225)&&std::equal(data.begin(),data.begin()+8,"GLDREC01"),"Original Gold record vectors");
    auto &m=game.machine();unsigned at=12;
    for(unsigned n=0;n<16;++n){
        const auto source=data.data()+at;at+=386;const auto saved=data.data()+at;at+=225;
        const auto receiver=data.data()+at;at+=386;const auto expected=data.data()+at;at+=386;
        for(unsigned i=0;i<386;++i)m.Write8(0xFFDF60+(i^1),source[i]);
        auto value=alpha::GameRecords::capture(m,false,true);need(std::equal(value.bytes.begin(),value.bytes.end(),saved),"Gold export differs from PS2");
        for(unsigned i=0;i<386;++i)m.Write8(0xFFDF60+(i^1),receiver[i]);
        auto before=m.ram;value.restore(m);
        for(unsigned i=0;i<386;++i)need(m.Read8(0xFFDF60+(i^1))==expected[i],"Gold import differs from PS2");
        for(unsigned i=0;i<before.size();++i)if(i<0xDF60||i>=0xE0E2)need(before[i]==m.ram[i],"Gold records changed unrelated RAM");
        auto bytes=value.encode(game.data().identity);need(alpha::GameRecords::decode(bytes,game.data().identity,false,true)==value,"Gold record file round trip");
        for(unsigned kind=0;kind<6;++kind){auto bad=bytes;if(kind==0)bad.back()^=1;if(kind==1)bad.pop_back();if(kind==2)bad.push_back(0);if(kind==3)bad[16]^=1;if(kind==4)bad[8]=2;if(kind==5)bad[12]^=1;
            bool rejected=false;try{alpha::GameRecords::decode(bad,game.data().identity,false,true);}catch(const std::exception&){rejected=true;}need(rejected,"Invalid Gold record file accepted");}
    }
    std::cout<<"Gold records: 16/16 original PS2 vectors; 225 persisted bytes; 96 invalid files rejected; unrelated RAM unchanged."<<std::endl;
}
int main(int argc,char **argv)try{
    if(argc!=5)return 2;need(sodium_init()>=0,"Sodium init");
    const auto root=std::filesystem::path(argv[1]);
    auto gold=std::make_shared<alpha::Assets>(root/"alpha2gold");
    auto alpha3=std::make_shared<alpha::Assets>(root/"alpha3");
    auto upper=std::make_shared<alpha::Assets>(root/"upper");
    need(gold->gold&&!gold->upper&&!alpha3->gold&&upper->upper,"Game identity");
    {alpha::NativeGame recordGame(gold);records(recordGame,argv[4]);}
    alpha::NativeGame game(gold),oracle(gold),a(alpha3),u(upper);
    oracle.machine().cpuMode=cps2recomp::M68K::Mode::Blocks;oracle.machine().soundMode=cps2recomp::Z80::Mode::Blocks;
    std::map<unsigned,rhk::net::Pads> inputs;std::ifstream script(argv[2]);std::string line;
    while(std::getline(script,line)){if(line.empty()||line[0]=='#')continue;std::istringstream row(line);unsigned n,p1,p2;need(bool(row>>n>>std::hex>>p1>>p2),"Input script");inputs[n]={p1,p2};}
    rhk::net::Pads pads{};const unsigned frames=std::stoul(argv[3]);
    unsigned firstReady=~0u;
    uint64_t audioEnergy=0;unsigned audibleFrames=0;
    for(unsigned n=0;n<frames;++n){
        if(auto it=inputs.find(n);it!=inputs.end())pads=it->second;
        auto x=game.step(pads),y=oracle.step(pads);
        bool audible=false;for(auto sample:x.audio){audioEnergy+=int64_t(sample)*sample;audible|=sample!=0;}
        if(audible)++audibleFrames;
        if(game.recordsReady()&&firstReady==~0u){firstReady=n;
            for(unsigned i=0;i<6;++i)need(game.machine().Read8(alpha::GoldOptions::addresses[i])==game.goldOptions().values[i]+(i==4),"Gold service did not import configured options");
            std::cout<<"Gold original import completed at tick="<<n<<std::endl;}
        need(x.audio==y.audio&&game.save()==oracle.save()&&std::equal(game.machine().Picture(),game.machine().Picture()+384*224,oracle.machine().Picture()),"Gold host reference mismatch");
        if(n<120){a.step({});u.step({});}
        if(n%600==0)std::cout<<"Gold host tick="<<n<<std::endl;
    }
    need(!game.machine().cpu.interpreted&&!game.machine().soundCpu.interpreted,"Gold interpreted code");
    need(!a.machine().cpu.interpreted&&!u.machine().cpu.interpreted,"Existing game dispatch interpreted code");
    need(!game.resourceMap().missing&&!game.resourceMap().truncated,"Gold resource loss");
    if(frames>=1200)need(audioEnergy>1000000&&audibleFrames>60,"Gold gameplay audio stayed silent");
    auto saved=game.save();alpha::NativeGame cold(gold);cold.load(saved);need(cold.save()==saved,"Gold cold save restore");
    for(unsigned n=0;n<30;++n){auto x=game.step({}),y=cold.step({});need(x.audio==y.audio&&game.save()==cold.save()&&std::equal(game.machine().Picture(),game.machine().Picture()+384*224,cold.machine().Picture()),"Gold replay mismatch");}
    unsigned rejects=0;
    for(auto *other:{&a,&u}){auto before=other->save();try{other->load(saved);}catch(const std::exception&){++rejects;}need(other->save()==before,"Cross-game rejection changed state");}
    need(rejects==2,"Gold save accepted by another game");
    for(auto target:{alpha3,upper,gold}){game.select(target);alpha::NativeGame fresh(target);need(game.save()==fresh.save(),"Game selection retained another game's state");}
    std::cout<<"Gold host: "<<frames<<"/"<<frames<<" native/reference state, picture and audio frames; zero interpreter execution; 30 replay frames; cold restore; two transactional cross-game rejections; three clean game switches. Options, records and widescreen are separate acceptance gates.\n";
    std::cout<<"Actual gameplay audio: "<<audibleFrames<<" audible frames, squared-sample energy="<<audioEnergy<<".\n";
    return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 3;}
