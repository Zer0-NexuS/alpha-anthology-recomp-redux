// Actual Alpha 3 and Upper coexistence: CPU dispatch, gameplay, saves and replay.
#include "../src/native_game.h"
#include "../src/game_records.h"
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <thread>
#include <stdexcept>
#include <sodium.h>

using alpha::NativeGame;
using rhk::net::Pads;
void need(bool ok,const char *message){if(!ok)throw std::runtime_error(message);}
void reference(NativeGame &g){g.machine().cpuMode=cps2recomp::M68K::Mode::Blocks;g.machine().soundMode=cps2recomp::Z80::Mode::Blocks;}
void records(const std::shared_ptr<alpha::Assets> &assets,const std::filesystem::path &path){
    NativeGame game(assets);auto &m=game.machine();
    std::ifstream file(path,std::ios::binary);need(bool(file),"Missing original-MIPS record vectors");
    std::vector<uint8_t> data{std::istreambuf_iterator<char>(file),{}};
    const unsigned size=(assets->upper?210:174)*16;
    need(data.size()==12+32*(1+4*size)&&std::equal(data.begin(),data.begin()+8,"RECVEC01"),"Record vector shape");
    unsigned at=12;
    for(unsigned n=0;n<32;++n){
        bool clear=data[at++];auto source=data.data()+at;at+=size;auto exported=data.data()+at;at+=size;auto receiver=data.data()+at;at+=size;auto imported=data.data()+at;at+=size;
        for(unsigned i=0;i<size;++i)m.Write8(alpha::GameRecords::address+(i^1),source[i]);
        auto saved=alpha::GameRecords::capture(m,assets->upper);
        need(std::equal(saved.bytes.begin(),saved.bytes.end(),exported),"Record export differs from original MIPS");
        for(unsigned i=0;i<size;++i)m.Write8(alpha::GameRecords::address+(i^1),receiver[i]);m.Write8(0xFF80E8,clear);
        auto before=m.ram;saved.restore(m);
        for(unsigned i=0;i<size;++i)need(m.Read8(alpha::GameRecords::address+(i^1))==imported[i],"Record import differs from original MIPS");
        for(unsigned i=0;i<before.size();++i)if(i<0x23C4||i>=0x23C4+size)need(before[i]==m.ram[i],"Record import changed unrelated RAM");
        auto bytes=saved.encode(assets->identity);need(alpha::GameRecords::decode(bytes,assets->identity,assets->upper)==saved,"Record file round trip");
        for(unsigned kind=0;kind<6;++kind){auto bad=bytes;if(kind==0)bad.back()^=1;if(kind==1)bad.resize(bad.size()-1);if(kind==2)bad.push_back(0);if(kind==3)bad[16]^=1;if(kind==4)bad[8]=2;if(kind==5){bad[92]=1;crypto_hash_sha256(bad.data()+48,bad.data()+80,size);}bool rejected=false;try{alpha::GameRecords::decode(bad,assets->identity,assets->upper);}catch(const std::exception&){rejected=true;}need(rejected,"Invalid records accepted");}
    }
    std::cout<<assets->title()<<" records: 32/32 original-MIPS export/import vectors; "<<size/16<<" records; 192 invalid files rejected; unrelated RAM unchanged."<<std::endl;
}
void compare(NativeGame &native,NativeGame &oracle,const rhk::net::Output &a,const rhk::net::Output &b,unsigned tick,const char *title){
    if(native.save()!=oracle.save()||a.audio!=b.audio||!std::equal(native.machine().Picture(),native.machine().Picture()+384*224,oracle.machine().Picture()))
        throw std::runtime_error(std::string(title)+" mismatch at "+std::to_string(tick));
    need(!native.machine().cpu.interpreted&&!native.machine().soundCpu.interpreted,"Unexpected interpreter execution");
}
int main(int argc,char **argv)try{
    if(argc!=4&&argc!=5)throw std::runtime_error("usage: collection_dispatch runtime_root input_script frames [record_vector_folder]");
    need(sodium_init()>=0,"sodium init");
    auto a=std::make_shared<alpha::Assets>(std::filesystem::path(argv[1])/"alpha3");
    auto u=std::make_shared<alpha::Assets>(std::filesystem::path(argv[1])/"upper");
    need(!a->upper&&u->upper,"Distinct game identity");
    if(argc==5){records(a,std::filesystem::path(argv[4])/"record_kernel_vectors.bin");records(u,std::filesystem::path(argv[4])/"upper_record_kernel_vectors.bin");}
    if(argc==5&&std::string(argv[3])=="0")return 0;
    // First initialization happens concurrently; each CPU must select its own
    // immutable dispatch even when guest addresses are identical.
    NativeGame firstA(a),firstU(u),serialA(a),serialU(u);
    std::exception_ptr errorA,errorU;
    std::thread ta([&]{try{for(unsigned n=0;n<120;++n)firstA.step({});}catch(...){errorA=std::current_exception();}});
    std::thread tu([&]{try{for(unsigned n=0;n<120;++n)firstU.step({});}catch(...){errorU=std::current_exception();}});
    ta.join();tu.join();if(errorA)std::rethrow_exception(errorA);if(errorU)std::rethrow_exception(errorU);
    for(unsigned n=0;n<120;++n){serialA.step({});serialU.step({});}
    need(firstA.save()==serialA.save()&&firstU.save()==serialU.save(),"Concurrent game dispatch differs from serial");
    NativeGame gameA(a),gameU(u),oracleA(a),oracleU(u);reference(oracleA);reference(oracleU);
    std::map<unsigned,Pads> inputs;std::ifstream script(argv[2]);std::string line;
    while(std::getline(script,line)){if(line.empty()||line[0]=='#')continue;std::istringstream row(line);unsigned n,p1,p2;if(!(row>>n>>std::hex>>p1>>p2))throw std::runtime_error("Input script");inputs[n]={p1,p2};}
    Pads pads{};unsigned frames=std::stoul(argv[3]),fightA=0,fightU=0;
    for(unsigned n=0;n<frames;++n){
        if(auto i=inputs.find(n);i!=inputs.end())pads=i->second;
        auto aa=gameA.step(pads),ua=gameU.step(pads),ab=oracleA.step(pads),ub=oracleU.step(pads);
        compare(gameA,oracleA,aa,ab,n,"Alpha 3");compare(gameU,oracleU,ua,ub,n,"Upper");
        fightA+=gameA.machine().Read16(0xFF8000)==2&&gameA.machine().Read16(0xFF8008)==6;
        fightU+=gameU.machine().Read16(0xFF8000)==2&&gameU.machine().Read16(0xFF8008)==6;
        if(n%300==0){std::cout<<"tick="<<n<<" Alpha3="<<gameA.machine().cpu.pc<<" Upper="<<gameU.machine().cpu.pc<<" fights="<<fightA<<","<<fightU<<std::endl;}
    }
    need(fightA&&fightU,"Both games must reach actual fights");
    auto keptA=gameA.save(),keptU=gameU.save();bool rejected=false;
    try{gameU.load(keptA);}catch(const std::exception&){rejected=true;}
    need(rejected&&gameU.save()==keptU,"Cross-game state accepted or rejection changed state");
    NativeGame coldU(u);coldU.load(keptU);need(coldU.save()==keptU,"Upper cold restore");
    for(unsigned n=0;n<30;++n){auto x=gameU.step({}),y=coldU.step({});compare(gameU,coldU,x,y,n,"Upper replay");}
    gameU.select(a);NativeGame freshA(a);need(gameU.save()==freshA.save(),"Upper to Alpha 3 reset differs");
    gameU.select(u);NativeGame freshU(u);need(gameU.save()==freshU.save(),"Alpha 3 to Upper reset differs");
    std::cout<<"Collection dispatch: "<<frames<<"/"<<frames<<" state/picture/audio comparisons per game; fights="<<fightA<<","<<fightU<<"; concurrent 120 ticks/game matched; 30 replay frames; cold restore, two switches and transactional cross-game rejection passed. Native interpreters=0/0."<<std::endl;
}catch(const std::exception&e){std::cerr<<e.what()<<std::endl;return 1;}
