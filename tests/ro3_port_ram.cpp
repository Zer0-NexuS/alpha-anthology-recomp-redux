#include "../src/native_game.h"
#include <fstream>
#include <iostream>
#include <sodium.h>

void need(bool b,const char *why){if(!b)throw std::runtime_error(why);}
std::vector<uint8_t> read(const std::filesystem::path &p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Missing fixture");return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char **argv)try{
    if(argc!=4)return 2;auto assets=std::make_shared<alpha::Assets>(argv[1]);alpha::NativeGame game(assets);auto &m=game.machine();unsigned words=0;
    for(uint32_t at=0xF00000;at<0xFB0000;at+=2){
        const uint16_t value=uint16_t((at/2)*40503+7);m.Write16(at,value);need(m.Read16(at)==value,"Private RAM word mismatch");
        need(m.Read8(at)==uint8_t(value>>8)&&m.Read8(at+1)==uint8_t(value),"Private RAM byte endian mismatch");
        m.Write8(at,0x5A);need(m.Read16(at)==uint16_t(0x5A00|(value&255)),"High-byte write damaged low byte");
        m.Write8(at+1,0xA5);need(m.Read16(at)==0x5AA5,"Low-byte write damaged high byte");++words;
    }
    m.soundRam[0]=0x3C;m.Write16(0xF18000,0xBEEF);need(m.Read16(0x618000)==0xFF3C&&m.Read16(0xF18000)==0xBEEF,"Private RAM damaged the translated QSound window");
    auto full=game.save();need(full[8]==6,"Private RAM snapshot schema mismatch");alpha::NativeGame cold(assets);cold.load(full);need(cold.save()==full&&cold.machine().Read16(0xF18000)==0xBEEF,"Private RAM cold snapshot mismatch");
    constexpr unsigned src[]={0xC126,0xC129,0xC128,0xC12C,0xC12C,0xC12F,0xC171,0xC124,0xC127,0xC137,0xC130,0xC12E};
    constexpr unsigned dst[]={0x11,0x10,0x13,0x12,0x15,0x14,0x12,0x09,0x08,0x0B,0x0A,0x0D};
    for(unsigned i=0;i<12;++i){const auto *p=assets->rom.program.data()+0x91F66+i*8;
        need(p[0]==0x13&&p[1]==0xED&&p[2]==(src[i]>>8)&&p[3]==(src[i]&255)&&p[4]==0&&p[5]==0xF0&&p[6]==0x0A&&p[7]==dst[i],"Original training export operands changed");}
    unsigned transfers=0;
    for(unsigned value=0;value<16;++value)for(unsigned flags=0;flags<32;++flags){
        for(unsigned i=0;i<12;++i)m.Write8(0xFF0000+0x8000+int16_t(src[i]),uint8_t(value*17+src[i]));
        m.Write8(0xFF4135,value+3);m.Write8(0xFF4134,value+5);m.Write8(0xFF8117,0);
        auto &cpu=m.cpu;cpu.pc=0x91F66;cpu.a[5]=0xFF8000;cpu.a[7]=0xFF7000;cpu.SetSR(0x2700|flags);
        cpu.Run(cpu.cycles+1,cps2recomp::M68K::Mode::Native);
        std::array<uint8_t,0x18> expected{};
        for(unsigned i=0;i<12;++i)expected[dst[i]]=m.Read8(0xFF0000+0x8000+int16_t(src[i]));
        for(unsigned i=0;i<12;++i)need(m.Read8(0xF00A00+dst[i])==expected[dst[i]],"Native training export did not retain console variables");
        need(m.Read8(0xF00A00)==value+3&&m.Read8(0xF00A03)==value+5,"Native training game-option transfer mismatch");++transfers;
    }
    need(!m.cpu.interpreted&&!m.soundCpu.interpreted,"Private RAM transfer interpreted game code");
    for(unsigned schema=1;schema<=2;++schema){auto legacy=read(argv[schema+1]);need(legacy[8]==schema,"Wrong legacy fixture schema");game.load(legacy);auto upgraded=game.save();
        const size_t prefix=legacy.size()-(schema==2?12:0);need(upgraded[8]==6&&std::equal(legacy.begin()+80,legacy.begin()+prefix,upgraded.begin()+80),"Legacy machine/resource prefix changed");
        need(game.machine().Read16(0xF00A00)==0&&game.machine().Read16(0xFAFFFE)==0,"Legacy private RAM was not initialized");
        auto bad=upgraded;const size_t portOffset=prefix;bad[portOffset]^=1;crypto_hash_sha256(bad.data()+48,bad.data()+80,bad.size()-80);
        bool rejected=false;try{game.load(bad);}catch(const std::exception&){rejected=true;}need(rejected&&game.save()==upgraded,"Invalid private RAM layout changed game state");
    }
    std::cout<<"Private console RAM: "<<words<<"/360448 words; paired bytes and masked writes; QSound isolation; schema-6 cold restore; "<<transfers<<"/512 actual native training exports; schema-1/2 structural migration and transactional invalid-layout rejection passed. Interpreters=0,0.\n";
    return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<"\n";return 3;}
