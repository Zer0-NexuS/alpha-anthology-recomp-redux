#include "../src/native_game.h"
#include "../src/game_records.h"
#include <fstream>
#include <iostream>
#include <sodium.h>

void need(bool b,const char *why){if(!b)throw std::runtime_error(why);}
std::vector<uint8_t> read(const std::filesystem::path &p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Missing fixture");return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char **argv)try{
    if(argc!=4)return 2;auto assets=std::make_shared<alpha::Assets>(argv[1]);alpha::NativeGame game(assets);
    auto data=read(argv[2]);need(data.size()>=12&&std::equal(data.begin(),data.begin()+8,"RECVEC01"),"Invalid record reference vectors");
    unsigned count=unsigned(data[8])|(unsigned(data[9])<<8)|(unsigned(data[10])<<16)|(unsigned(data[11])<<24);
    constexpr unsigned size=alpha::GameRecords::size;need(count==32&&data.size()==12+count*(1+4*size),"Reference-vector shape");
    auto &m=game.machine();unsigned at=12;
    for(unsigned n=0;n<count;++n){
        const bool clear=data[at++];auto source=data.data()+at;at+=size;auto exported=data.data()+at;at+=size;auto receiver=data.data()+at;at+=size;auto imported=data.data()+at;at+=size;
        for(unsigned i=0;i<size;++i)m.Write8(alpha::GameRecords::address+(i^1),source[i]);
        auto saved=alpha::GameRecords::capture(m);need(std::equal(saved.bytes.begin(),saved.bytes.end(),exported),"Record exporter disagrees with original MIPS kernel");
        for(unsigned i=0;i<size;++i)m.Write8(alpha::GameRecords::address+(i^1),receiver[i]);m.Write8(0xFF80E8,clear);
        auto before=m.ram;saved.restore(m);
        for(unsigned i=0;i<size;++i)need(m.Read8(alpha::GameRecords::address+(i^1))==imported[i],"Record importer disagrees with original MIPS kernel");
        for(unsigned i=0;i<before.size();++i)if(i<0x23C4||i>=0x2EA4)need(before[i]==m.ram[i],"Record importer touched unrelated work RAM");
        auto encoded=saved.encode(assets->identity);need(alpha::GameRecords::decode(encoded,assets->identity)==saved,"Record file round trip");
        for(unsigned badCase=0;badCase<6;++badCase){auto bad=encoded;
            if(badCase==0)bad.back()^=1;
            if(badCase==1)bad.resize(bad.size()-1);
            if(badCase==2)bad.push_back(0);
            if(badCase==3)bad[16]^=1;
            if(badCase==4)bad[8]=2;
            if(badCase==5){bad[80+12]=1;crypto_hash_sha256(bad.data()+48,bad.data()+80,size);}
            bool rejected=false;try{alpha::GameRecords::decode(bad,assets->identity);}catch(const std::exception&){rejected=true;}need(rejected,"Invalid record file accepted");
        }
    }
    game.reset(0);for(unsigned n=0;n<121;++n)game.step({n>=90&&n<94?0x400u:0,0});
    need(game.machine().Read16(0xFF8000)==4,"Original default record initialization not reached");
    auto defaults=alpha::GameRecords::capture(game.machine());need(defaults.valid(),"Original defaults invalid");
    auto baseline=game.save();defaults.restore(game.machine());need(game.save()==baseline,"Default record import changed baseline native state");
    auto legacy=read(argv[3]);alpha::NativeGame match(assets);match.load(legacy);auto original=match.save();
    auto records=alpha::GameRecords::capture(match.machine());records.restore(match.machine());need(match.save()==original,"Record copy changed PA001 combat snapshot");
    auto changed=records;changed.bytes[0]^=0x10;changed.restore(match.machine());
    auto file=changed.encode(assets->identity);alpha::NativeGame cold(assets);for(unsigned n=0;n<121;++n)cold.step({n>=90&&n<94?0x400u:0,0});
    alpha::GameRecords::decode(file,assets->identity).restore(cold.machine());need(alpha::GameRecords::capture(cold.machine())==changed,"Cold record restoration failed");
    defaults.restore(cold.machine());need(alpha::GameRecords::capture(cold.machine())==defaults,"Original record reset failed");
    need(!game.machine().cpu.interpreted&&!game.machine().soundCpu.interpreted&&!cold.machine().cpu.interpreted&&!cold.machine().soundCpu.interpreted,"Record check interpreted game code");
    std::cout<<"Records: "<<count<<"/32 original-MIPS export/import cases; 174 records each; unrelated RAM preserved; "<<count*6<<" invalid files rejected. Original defaults, PA001 snapshot identity, cold restore and reset passed. Interpreters=0,0.\n";
    return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<"\n";return 3;}
