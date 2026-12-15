// Reusable isolated board trace. Diagnostic execution is explicit and test-only.
#include "../src/ro3_resources.h"
#include "../third_party/cps2recomp/runtime/game.h"
#include "../third_party/cps2recomp/runtime/native.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>

namespace cps2recomp {Game &TheGame(){static Game game;return game;}}
using namespace cps2recomp;
namespace {
std::vector<uint8_t> read(const std::filesystem::path &p){
    std::ifstream f(p,std::ios::binary|std::ios::ate);
    if(!f||f.tellg()<0)throw std::runtime_error("Missing trace input: "+p.string());
    std::vector<uint8_t> bytes(static_cast<size_t>(f.tellg()));f.seekg(0);f.read(reinterpret_cast<char*>(bytes.data()),bytes.size());
    if(!f)throw std::runtime_error("Incomplete trace input");return bytes;
}
std::vector<uint8_t> state(Machine &m,alpha::Ro3Resources &r){
    std::vector<uint8_t> bytes;Archive ar(bytes,true);m.Serialize(ar);r.Serialize(ar);
    if(!ar.Ok())throw std::runtime_error("Trace state serialization failed");return bytes;
}
void picture(Machine &m,const std::filesystem::path &p){
    std::ofstream f(p,std::ios::binary);f<<"P6\n"<<m.PictureWidth()<<" 224\n255\n";
    for(unsigned i=0;i<m.PictureWidth()*224;++i){auto c=m.Picture()[i];char rgb[]={char(c),char(c>>8),char(c>>16)};f.write(rgb,3);}
    if(!f)throw std::runtime_error("Trace picture failed");
}
std::unique_ptr<Machine> traceMachine;
Machine *active=nullptr;
void fault(){
    if(!active)return;auto &m=*active;auto &c=m.cpu;
    std::fprintf(stderr,"ANTHOLOGY_FAULT frame=%llu pc=%06x sr=%04x mode=%04x/%04x/%04x\n",
        static_cast<unsigned long long>(m.frame),c.pc,c.SR(),m.Read16(0xFF8000),m.Read16(0xFF8004),m.Read16(0xFF8008));
    for(unsigned i=0;i<8;++i)std::fprintf(stderr,"D%u=%08x A%u=%08x\n",i,c.d[i],i,c.a[i]);
    std::fprintf(stderr,"HISTORY");for(unsigned i=0;i<64;++i)std::fprintf(stderr," %06x",c.history[(c.historyAt+i)%64]);std::fprintf(stderr,"\n");
}
}
int main(int argc,char **argv) try {
    if(argc!=3)throw std::runtime_error("usage: anthology_board assets output");
    const std::filesystem::path assets=argv[1],output=argv[2];std::filesystem::create_directories(output);
    const auto profile=std::getenv("ANTHOLOGY_GEMFIGHTER")?alpha::ResourceProfile::GemFighter():alpha::ResourceProfile::Alpha2();
    RomSet rom;rom.program=read(assets/"program.bin");rom.opcodes=rom.program;rom.graphics=read(assets/"graphics.bin");rom.soundProgram=read(assets/"sound_program.bin");rom.samples=read(assets/"samples.bin");
    traceMachine=std::make_unique<Machine>(rom);auto &m=*traceMachine;active=&m;std::atexit(fault);
    const bool diagnostic=std::getenv("ANTHOLOGY_DIAGNOSTIC")!=nullptr;
    m.cpuMode=diagnostic?M68K::Mode::Blocks:M68K::Mode::Native;m.soundMode=diagnostic?Z80::Mode::Blocks:Z80::Mode::Native;
    m.cpu.recording=m.soundCpu.recording=true;m.cpu.keepHistory=true;
    alpha::Ro3Resources resources(m,assets/"tables",profile);m.Reset();
    // Observe the unmodified game object stream before the board remaps it.
    // This is a trace-only copy; it never writes guest state or substitutes art.
    std::vector<uint16_t> originalObjects(0x8000);
    auto resourceWrite=m.resourceWrite;
    m.resourceWrite=[&](uint32_t at,uint16_t value,uint16_t mask){
        if(at>=0x700000&&at<0x710000){auto &v=originalObjects[(at-0x700000)/2];v=(v&~mask)|(value&mask);}
        return resourceWrite(at,value,mask);
    };
    if(auto path=std::getenv("ANTHOLOGY_GEM_CALLBACK_CHECK")){
        const auto fixture=read(path);
        auto word=[](const uint8_t *p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);};
        if(diagnostic||fixture.size()<12||!std::equal(fixture.begin(),fixture.begin()+8,"GEMLEAF1")||fixture.size()!=12+16*word(fixture.data()+8))throw std::runtime_error("Invalid Gem Fighter callback fixture");
        auto &c=m.cpu;unsigned checked=0;
        for(unsigned n=0;n<word(fixture.data()+8);++n){const auto *v=fixture.data()+12+n*16;
            c.d[0]=0xAABBCCDD;c.d[1]=0x11223344;c.a[0]=0x55667788;c.a[5]=0xFF8000;c.a[6]=0xFF8400;c.a[7]=0xFF7000;c.SetSR(0x2700);c.pc=word(v);
            m.Write16(0xFF7000,0x00AB);m.Write16(0xFF7002,0xCDEE);m.Write16(0xFF8404,0xA5A5);m.Write16(0xFF8406,0x5A5A);m.Write8(0xFF8507,0xFF);
            for(unsigned step=0;c.pc!=0xABCDEE&&step<40;++step)c.Run(c.cycles+1,M68K::Mode::Native);
            const uint32_t state=m.Read16(0xFF8404)|(uint32_t(m.Read16(0xFF8406))<<16);
            if(c.pc!=0xABCDEE||c.a[7]!=0xFF7004||c.a[6]!=0xFF8400||c.a[5]!=0xFF8000||c.a[0]!=0x55667788||c.d[0]!=0xAABBCCDD||c.d[1]!=0x11223344||state!=word(v+4)||m.Read8(0xFF8507)!=word(v+8))
                throw std::runtime_error("Gem Fighter original leaf callback differs at case "+std::to_string(n));
            ++checked;
        }
        if(c.interpreted)throw std::runtime_error("Gem Fighter callback used an interpreter");
        std::printf("Original Gem Fighter leaf callbacks: %u/%u native state/parameter/register cases passed; interpreters=0.\n",checked,checked);active=nullptr;return 0;
    }
    if(auto path=std::getenv("ANTHOLOGY_GEM_INPUT_CHECK")){
        const auto fixture=read(path);
        if(diagnostic||fixture.size()!=52||!std::equal(fixture.begin(),fixture.begin()+8,"GEMINP02"))throw std::runtime_error("Invalid Gem Fighter input vectors");
        auto word=[](const uint8_t *p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);};
        unsigned checked=0;auto &c=m.cpu;
        for(unsigned player=0;player<2;++player)for(unsigned directions=0;directions<16;++directions)
        for(unsigned attacks=0;attacks<8;++attacks)for(unsigned start=0;start<2;++start){
            c.d[0]=0xAABBCCDD;c.d[1]=0x11223344;c.a[5]=0xFF8000;c.a[7]=0xFF7000;c.SetSR(0x2700);c.pc=word(fixture.data()+8+player*4);
            m.Write16(0xFF7000,0x00AB);m.Write16(0xFF7002,0xCDEE);
            m.Write16(0xFF805C+player*4,directions|(attacks<<8));m.Write8(0xFF8066,start<<player);
            m.Write16(0xFF879A,0x5A5A);m.Write16(0xFF8B9A,0x5A5A);
            for(unsigned step=0;c.pc!=0xABCDEE&&step<40;++step)c.Run(c.cycles+1,M68K::Mode::Native);
            const unsigned expected=directions|(attacks<<8)|(start<<15);
            if(c.pc!=0xABCDEE||c.a[7]!=0xFF7004||c.a[5]!=0xFF8000||c.d[0]!=0xAABBCCDD||c.d[1]!=0x11223344||
               m.Read16(0xFF879A+player*0x400)!=expected||m.Read16(0xFF879A+(1-player)*0x400)!=0x5A5A)
                throw std::runtime_error("Gem Fighter original input packing differs at case "+std::to_string(checked));
            ++checked;
        }
        if(c.interpreted)throw std::runtime_error("Gem Fighter input bridge used an interpreter");
        std::printf("Original Gem Fighter player-input bridges: %u/%u native cases passed; preserved registers and other player; interpreters=0.\n",checked,checked);
        checked=0;
        for(unsigned directions=0;directions<16;++directions)for(unsigned attacks=0;attacks<8;++attacks)
        for(unsigned start=0;start<2;++start){
            const uint32_t input=0xABCD00F0|directions|(attacks<<8)|(start<<15);
            c.d[0]=input;c.d[1]=0x11223344;c.a[0]=0x55667788;c.a[7]=0xFF7000;c.SetSR(0x2700);c.pc=word(fixture.data()+16);
            m.Write16(0xFF7000,0x00AB);m.Write16(0xFF7002,0xCDEE);
            for(unsigned step=0;c.pc!=0xABCDEE&&step<40;++step)c.Run(c.cycles+1,M68K::Mode::Native);
            const auto p=fixture.data()+20+directions*2;
            const uint32_t expected=(input&~15u)|(uint32_t(p[0])|(uint32_t(p[1])<<8));
            if(c.pc!=0xABCDEE||c.a[7]!=0xFF7004||c.d[0]!=expected||c.d[1]!=0x11223344||c.a[0]!=0x55667788)
                throw std::runtime_error("Gem Fighter original direction normalization differs at case "+std::to_string(checked));
            ++checked;
        }
        if(c.interpreted)throw std::runtime_error("Gem Fighter direction normalizer used an interpreter");
        std::printf("Original Gem Fighter direction normalizer: %u/%u native cases passed; preserved other input bits/registers; interpreters=0.\n",checked,checked);active=nullptr;return 0;
    }
    if(auto path=std::getenv("ANTHOLOGY_ACTION_CHECK")){
        const auto vectors=read(path);
        auto word=[](const uint8_t *p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);};
        if(diagnostic||vectors.size()<16||!std::equal(vectors.begin(),vectors.begin()+8,"ALP2ACT1")||
            vectors.size()!=16+12*size_t(word(vectors.data()+12)))throw std::runtime_error("Invalid original action vectors");
        unsigned checked=0;auto &c=m.cpu;
        for(unsigned n=0;n<word(vectors.data()+12);++n){const auto *v=vectors.data()+16+n*12;
            c.a[6]=0xFF8400;c.a[5]=0xFF8000;c.a[7]=0xFF7000;c.a[0]=0xDDCCAA;
            c.d[0]=0xABCD0000;c.d[1]=0xBCDE0000;c.SetSR(0x2700);c.pc=word(vectors.data()+8);
            m.Write8(0xFF8483,word(v));m.Write8(0xFF843C,word(v+4));
            m.Write16(0xFF7000,0x00AB);m.Write16(0xFF7002,0xCDEE);
            for(unsigned step=0;c.pc!=word(v+8)&&step<40;++step)c.Run(c.cycles+1,M68K::Mode::Native);
            if(c.pc!=word(v+8)||c.a[7]!=0xFF7000||m.Read8(0xFF843C))
                throw std::runtime_error("Native action dispatch differs from original character="+std::to_string(word(v))+" action="+std::to_string(word(v+4)));
            ++checked;
        }
        if(c.interpreted)throw std::runtime_error("Action dispatch used an interpreter");
        std::printf("Original Alpha 2 family action dispatch: %u/%u native cases passed; interpreters=0.\n",checked,checked);active=nullptr;return 0;
    }
    std::vector<uint8_t> hooks(rom.program.size()/2);hooks[0]=1;
    for(unsigned pc=0xA00;pc<0xA80;pc+=8)hooks[pc/2]=1;
    m.cpu.ownHooked=hooks.data();m.cpu.ownHookedSize=rom.program.size();
    m.cpu.ownHook=[](M68K&,uint32_t){fault();std::exit(86);return false;};
    std::map<unsigned,std::array<uint16_t,2>> inputs;
    if(auto path=std::getenv("ANTHOLOGY_INPUTS")){
        std::ifstream f(path);if(!f)throw std::runtime_error("Missing trace input script");std::string line;
        while(std::getline(f,line)){if(line.empty()||line[0]=='#')continue;std::istringstream row(line);unsigned tick,p1,p2;
            if(!(row>>tick>>std::hex>>p1>>p2)||p1>0xFFF||p2>0xFFF)throw std::runtime_error("Invalid trace input");inputs[tick]={uint16_t(p1),uint16_t(p2)};}
    }
    const unsigned frames=std::getenv("ANTHOLOGY_FRAMES")?std::stoul(std::getenv("ANTHOLOGY_FRAMES")):600;
    std::unique_ptr<Machine> reference;std::unique_ptr<alpha::Ro3Resources> referenceResources;
    if(std::getenv("ANTHOLOGY_COMPARE_REFERENCE")){
        if(diagnostic)throw std::runtime_error("Reference comparison requires native primary execution");
        reference=std::make_unique<Machine>(rom);reference->cpuMode=M68K::Mode::Blocks;reference->soundMode=Z80::Mode::Blocks;
        referenceResources=std::make_unique<alpha::Ro3Resources>(*reference,assets/"tables",profile);reference->Reset();
    }
    auto begin=std::chrono::steady_clock::now();
    for(unsigned n=0;n<frames;++n){
        if(auto it=inputs.find(n);it!=inputs.end()){m.players[0]=it->second[0];m.players[1]=it->second[1];}
        if(inputs.empty())m.players[0]=(n>=360&&n<363)?0x400:(n>=430&&n<433)?0x10:0;
        m.RunFrame();resources.AudioFrame();
        if(reference){
            std::copy(std::begin(m.players),std::end(m.players),std::begin(reference->players));reference->RunFrame();referenceResources->AudioFrame();
            if(state(m,resources)!=state(*reference,*referenceResources)||m.audio!=reference->audio||m.PictureWidth()!=reference->PictureWidth()||
                !std::equal(m.Picture(),m.Picture()+m.PictureWidth()*224,reference->Picture()))throw std::runtime_error("Native/reference divergence at "+std::to_string(n));reference->audio.clear();
        }
        m.audio.clear();
        if(n%60==0){
            if(std::getenv("ANTHOLOGY_DEBUG_SOUND"))std::fprintf(stderr,"SOUND frame=%u pc=%04x ready=%02x request=%02x bank=%02x interpreted=%llu\n",n,m.soundCpu.pc,m.soundRam[0xFFF],m.soundRam[15],m.Mapping(),static_cast<unsigned long long>(m.soundCpu.interpreted));
            std::set<uint32_t> colours(m.Picture(),m.Picture()+m.PictureWidth()*224);
            std::printf("frame=%u pc=%06x mode=%04x/%04x/%04x colours=%zu lists=%llu tiles=%llu missing=%llu interpreted=%llu/%llu\n",n,m.cpu.pc,m.Read16(0xFF8000),m.Read16(0xFF8004),m.Read16(0xFF8008),colours.size(),static_cast<unsigned long long>(resources.lists),static_cast<unsigned long long>(resources.tiles),static_cast<unsigned long long>(resources.missing),static_cast<unsigned long long>(m.cpu.interpreted),static_cast<unsigned long long>(m.soundCpu.interpreted));std::fflush(stdout);
            picture(m,output/("frame_"+std::to_string(n)+".ppm"));
            auto raw=[&](const auto &data,const char *suffix){std::ofstream f(output/("frame_"+std::to_string(n)+"_"+suffix),std::ios::binary);f.write(reinterpret_cast<const char*>(std::data(data)),std::size(data)*sizeof(data[0]));};
            raw(m.ram,"ram.bin");raw(m.videoRam,"vram.bin");raw(m.objectRam,"objects.bin");raw(m.extraRam,"kernel.bin");
            raw(originalObjects,"original_objects.bin");
        }
    }
    if(std::getenv("ANTHOLOGY_RESTORE_CHECK")){
        auto saved=state(m,resources);Machine cold(rom);cold.cpuMode=M68K::Mode::Native;cold.soundMode=Z80::Mode::Native;
        alpha::Ro3Resources restored(cold,assets/"tables",profile);cold.Reset();Archive ar(saved,false);cold.Serialize(ar);restored.Serialize(ar);
        if(!ar.Ok()||state(cold,restored)!=saved)throw std::runtime_error("Cold restore differs");
        for(unsigned n=0;n<120;++n){m.players[0]=cold.players[0]=n<30?0x11:0;m.players[1]=cold.players[1]=0;m.RunFrame();resources.AudioFrame();cold.RunFrame();restored.AudioFrame();
            if(state(m,resources)!=state(cold,restored)||m.audio!=cold.audio||!std::equal(m.Picture(),m.Picture()+m.PictureWidth()*224,cold.Picture()))throw std::runtime_error("Cold replay differs");m.audio.clear();cold.audio.clear();}
        std::puts("Cold native restore/replay: 120/120 state, picture and audio frames identical.");
    }
    const auto bytes=state(m,resources);std::ofstream dump(output/"state.bin",std::ios::binary);dump.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
    auto entries=[&](const auto &data,const char *name){std::set<uint32_t> unique(data.begin(),data.end());std::ofstream f(output/name);for(auto pc:unique){char hex[16];std::snprintf(hex,sizeof(hex),"%06x\n",pc);f<<hex;}};
    entries(m.cpu.newEntries,"main_entries.txt");entries(m.soundCpu.newEntries,"sound_entries.txt");
    std::printf("completed=%u native=%d reference_frames=%u interpreted=%llu/%llu seconds=%.6f\n",frames,!diagnostic,reference?frames:0,static_cast<unsigned long long>(m.cpu.interpreted),static_cast<unsigned long long>(m.soundCpu.interpreted),std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count());active=nullptr;return 0;
}catch(const std::exception &e){std::fprintf(stderr,"%s\n",e.what());fault();active=nullptr;return 2;}
