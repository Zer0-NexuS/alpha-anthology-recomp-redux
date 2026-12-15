#include "../src/native_game.h"
#include "../src/gold_program.h"
#include <fstream>
#include <iostream>
#include <sodium.h>
void need(bool ok,const char *why){if(!ok)throw std::runtime_error(why);}
int main(int argc,char **argv)try{
    if(argc!=3)return 2;need(sodium_init()>=0,"Sodium init");
    auto assets=std::make_shared<alpha::Assets>(argv[1]);need(assets->gold,"Gold assets required");
    alpha::NativeGame game(assets);auto &m=game.machine();auto &c=m.cpu;
    std::ifstream f(argv[2],std::ios::binary);std::vector<uint8_t> data{std::istreambuf_iterator<char>(f),{}};
    need(data.size()==20+4800*13+3584*6+4*4&&std::equal(data.begin(),data.begin()+8,"GLDOPT02"),"Gold option vector shape");
    size_t at=20;
    for(unsigned n=0;n<4800;++n){
        alpha::GoldOptions options;for(auto &v:options.values)v=data[at++];
        const auto expected=data.data()+at;at+=7;
        for(unsigned i=0;i<m.ram.size();++i)m.ram[i]=(i*13+n)&255;
        auto before=m.ram;options.apply(m);
        for(unsigned i=0;i<6;++i)need(m.Read8(alpha::GoldOptions::addresses[i])==expected[i],"Gold option copy differs from original PS2");
        need(m.Read8(0xFF8099)==expected[6],"Gold continue flag differs");
        for(unsigned i=0;i<before.size();++i){bool allowed=i==0x8099||i==0x5754||i==0x5756||i==0x5757||(i>=0x5732&&i<0x573a);
            for(auto a:alpha::GoldOptions::addresses)allowed|=i==a-0xFF0000;
            if(!allowed)need(m.ram[i]==before[i],"Gold option copy changed unrelated RAM");}
    }
    unsigned cases=0;
    for(unsigned n=0;n<3584;++n){
        const unsigned reader=data[at++],byte=data[at++];
        const unsigned expected=data[at]|unsigned(data[at+1])<<8|unsigned(data[at+2])<<16|unsigned(data[at+3])<<24;at+=4;
        const unsigned bit=reader<8?reader:reader-8;const uint16_t disp=reader<8?0xD754:0xD757;
        const uint32_t pc=alpha::goldFlagReader+8*reader;
        const uint8_t code[]={0x08,0x2D,0,uint8_t(bit),uint8_t(disp>>8),uint8_t(disp),0x4E,0x75};
        need(std::equal(code,code+8,assets->rom.program.begin()+pc),"Gold flag reader source changed");
        for(unsigned flags=0;flags<32;++flags){
            m.Write8(0xFF8000+int16_t(disp),byte);c.a[5]=0xFF8000;c.a[7]=0xFF7000;
            c.flagC=flags&1;c.flagV=flags&2;c.flagZ=flags&4;c.flagN=flags&8;c.flagX=flags&16;
            auto d=c.d,a=c.a;c.CallGuest(pc);
            need(c.flagZ==!expected,"Gold native flag differs from original PS2");
            need(c.d==d&&c.a==a&&c.flagC==bool(flags&1)&&c.flagV==bool(flags&2)&&c.flagN==bool(flags&8)&&c.flagX==bool(flags&16),"Gold flag reader changed other registers");++cases;
        }
    }
    for(unsigned field=0;field<6;++field){alpha::GoldOptions invalid;invalid.values[field]=invalid.maximum[field]+1;
        const auto before=m.ram;bool rejected=false;try{invalid.apply(m);}catch(...){rejected=true;}need(rejected&&before==m.ram,"Invalid Gold option wrote RAM");}
    for(unsigned flags:{0x40u,0x80u,0xFFu}){alpha::GoldOptions invalid;invalid.extra[1]=flags;
        const auto before=m.ram;bool rejected=false;try{invalid.apply(m);}catch(...){rejected=true;}need(rejected&&before==m.ram,"Invalid Gold flags wrote RAM");}
    for(unsigned n=0;n<4;++n){alpha::GoldOptions options;options.versus={data[at],data[at+1]};
        auto before=m.ram;options.applyVersus(m);
        need(m.Read8(0xFF56E1)==data[at+2]&&m.Read8(0xFF56E0)==data[at+3],"Gold versus copy differs from original PS2");
        for(unsigned i=0;i<before.size();++i)if(i!=0x56E0&&i!=0x56E1)need(m.ram[i]==before[i],"Gold versus copy changed unrelated RAM");
        game.goldOptions(options);m.Write16(0xFF56E0,0xFFFF);c.a[5]=0xFF8000;c.a[7]=0xFF7000;c.CallGuest(alpha::goldVersusInitDone);
        need(m.Read8(0xFF56E1)==data[at+2]&&m.Read8(0xFF56E0)==data[at+3],"Gold native versus import hook differs");at+=4;
        for(auto pc:alpha::goldVersusActorCopies){c.pc=pc;c.a[5]=0xFF8000;
            c.cycles+=c.Step();c.cycles+=c.Step();
            need(m.Read8(0xFF84A4)==options.versus[0]&&m.Read8(0xFF88A4)==options.versus[1],"Gold original actor CPU selectors differ");}
    }
    need(!c.interpreted,"Gold flags used interpreter");
    alpha::GoldOptions maximum;maximum.values=maximum.maximum;maximum.extra={0xFF,0x3F};maximum.versus={1,1};
    need(alpha::GoldOptions::decode(maximum.encode())==maximum,"Gold option file round trip");
    for(auto text:{std::string("wrong"),maximum.encode()+"trailing",std::string(4097,'0'),std::string("ALPHAGOLD1\n8 0 0 0 0 0 0 0\n")}){
        bool rejected=false;try{alpha::GoldOptions::decode(text);}catch(...){rejected=true;}need(rejected,"Invalid Gold option file accepted");}
    alpha::NativeGame initialized(assets);initialized.goldOptions(maximum);
    unsigned imported=~0u;for(unsigned tick=0;tick<120;++tick){initialized.step({});if(initialized.recordsReady()&&imported==~0u)imported=tick;}
    need(imported!=~0u,"Original Gold import call never completed");
    need(initialized.machine().Read8(0xFF56E1)==1&&initialized.machine().Read8(0xFF56E0)==1,"Natural Gold startup did not import versus settings");
    auto snapshot=initialized.save();need(snapshot[8]==10,"Gold snapshot schema");
    alpha::NativeGame restored(assets);restored.load(snapshot);need(restored.save()==snapshot&&restored.goldOptions()==maximum&&restored.recordsReady(),"Gold options/initialization cold restore");
    auto legacy=snapshot;legacy.resize(legacy.size()-22);legacy[8]=4;
    const auto length=legacy.size()-80;for(unsigned n=0;n<4;++n)legacy[12+n]=length>>(8*n);
    crypto_hash_sha256(legacy.data()+48,legacy.data()+80,legacy.size()-80);
    alpha::NativeGame migrated(assets);migrated.load(legacy);auto expectedLegacy=maximum;expectedLegacy.versus={};
    need(migrated.goldOptions()==expectedLegacy&&migrated.recordsReady(),"Legacy Gold schema-4 preference migration failed");
    for(unsigned offset:{0u,1u,3u,8u}){auto bad=snapshot;bad[bad.size()-20-offset]=0xFE;
        crypto_hash_sha256(bad.data()+48,bad.data()+80,bad.size()-80);bool rejected=false;
        try{restored.load(bad);}catch(...){rejected=true;}need(rejected&&restored.save()==snapshot,"Invalid Gold service snapshot changed state");}
    initialized.reset(0);need(!initialized.recordsReady()&&initialized.goldOptions()==maximum,"Gold reset lost preferences or retained readiness");
    need(!initialized.machine().cpu.interpreted&&!restored.machine().cpu.interpreted,"Gold startup interpreted code");
    std::cout<<"Gold options: 4800/4800 original PS2 selector combinations; "<<cases<<"/114688 native flag-reader cases; 4 original versus copies/native hooks; 9 invalid settings rejected before mutation; file round trip, original-call initialization, cold schema-10 restore, legacy4migration, 4 invalid files and 4 authenticated invalid snapshots rejected; reset retains settings and clears readiness. Move-level option effects remain unverified.\n";
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
