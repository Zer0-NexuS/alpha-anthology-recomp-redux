// Isolated original Alpha bring-up and tracing; never a shipping interpreter.
#include "../src/ro3_resources.h"
#include "../third_party/cps2recomp/runtime/game.h"
#include "../third_party/cps2recomp/runtime/native.h"
#include "../third_party/cps2recomp/runtime/native_z80.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

namespace cps2recomp { Game &TheGame() {static Game game;return game;} }
using namespace cps2recomp;

static std::vector<uint8_t> read(const std::filesystem::path &path) {
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    if(!f||f.tellg()<0)throw std::runtime_error("Missing Alpha input: "+path.string());
    std::vector<uint8_t> data(static_cast<size_t>(f.tellg()));f.seekg(0);
    f.read(reinterpret_cast<char*>(data.data()),data.size());
    if(!f)throw std::runtime_error("Incomplete Alpha input");return data;
}

static void picture(Machine &m,const std::filesystem::path &path) {
    std::ofstream out(path,std::ios::binary);out<<"P6\n"<<m.PictureWidth()<<" 224\n255\n";
    for(unsigned i=0;i<m.PictureWidth()*224;++i){
        auto p=m.Picture()[i];char rgb[]={char(p),char(p>>8),char(p>>16)};out.write(rgb,3);
    }
    if(!out)throw std::runtime_error("Alpha capture failed");
}

static std::vector<uint8_t> state(Machine &m,alpha::Ro3Resources &resources) {
    std::vector<uint8_t> bytes;Archive ar(bytes,true);m.Serialize(ar);resources.Serialize(ar);
    if(!ar.Ok())throw std::runtime_error("Alpha state serialization failed");return bytes;
}

struct ServiceTrace {
    Machine *machine;mutable std::set<uint32_t> callers;
    uint64_t from=0,to=0;mutable unsigned lines=0;
};
static Machine *failureMachine=nullptr;
static void failureTrace() {
    if(!failureMachine)return;auto &m=*failureMachine;auto &c=m.cpu;
    std::fprintf(stderr,"ALPHA_FAILURE frame=%llu pc=%06x sr=%04x\n",
        static_cast<unsigned long long>(m.frame),c.pc,c.SR());
    for(unsigned r=0;r<8;++r)std::fprintf(stderr,"D%u=%08x A%u=%08x\n",r,c.d[r],r,c.a[r]);
    std::fprintf(stderr,"DISPATCH");
    for(unsigned i=0;i<64;++i)std::fprintf(stderr," %06x",c.history[(c.historyAt+i)%64]);
    std::fprintf(stderr,"\nSTACK");
    for(unsigned i=0;i<16;++i)std::fprintf(stderr," %04x",m.Read16(c.a[7]+2*i));
    std::fprintf(stderr,"\nMODE");
    for(unsigned i=0;i<16;++i)std::fprintf(stderr," %04x",m.Read16(0xFF8000+2*i));
    std::fprintf(stderr,"\nTASKS\n");
    for(unsigned i=0;i<16;++i)std::fprintf(stderr,"slot=%u status=%04x side=%04x%04x/%04x%04x\n",i,
        m.Read16(0xFF0000+32*i),m.Read16(0x663800+8*i),m.Read16(0x663802+8*i),
        m.Read16(0x663804+8*i),m.Read16(0x663806+8*i));
    std::fprintf(stderr,"\n");std::fflush(stderr);
}

int main(int argc,char **argv) try {
    if(argc!=3)throw std::runtime_error("usage: alpha_board assets output");
    const std::filesystem::path assets=argv[1],output=argv[2];
    std::filesystem::create_directories(output);
    RomSet rom;rom.program=read(assets/"program.bin");rom.opcodes=rom.program;
    rom.graphics=read(assets/"graphics.bin");rom.soundProgram=read(assets/"sound_program.bin");
    rom.samples=read(assets/"samples.bin");
    auto machine=std::make_unique<Machine>(rom);auto &m=*machine;
    failureMachine=&m;std::atexit(failureTrace);
    const bool diagnostic=std::getenv("ALPHA_DIAGNOSTIC")!=nullptr;
    const bool blocks=diagnostic&&std::string_view(std::getenv("ALPHA_DIAGNOSTIC"))=="blocks";
    m.cpuMode=diagnostic?(blocks?M68K::Mode::Blocks:M68K::Mode::Interpreter):M68K::Mode::Native;
    m.soundMode=diagnostic?(blocks?Z80::Mode::Blocks:Z80::Mode::Interpreter):Z80::Mode::Native;
    m.cpu.keepHistory=true;
    m.cpu.recording=true;m.soundCpu.recording=true;
    alpha::Ro3Resources resources(m,assets/"tables",alpha::ResourceProfile::Alpha());
    // Verify the independent Alpha private reservation does not change game RAM.
    m.Write16(0xFF0000,0x1234);m.Write16(0xE00000,0x5678);m.Write16(0xEF25FE,0x9ABC);
    if(m.Read16(0xFF0000)!=0x1234||m.Read16(0xE00000)!=0x5678||m.Read16(0xEF25FE)!=0x9ABC)
        throw std::runtime_error("Alpha private-state alias");
    m.Write16(0xFF0000,0);m.Write16(0xE00000,0);m.Write16(0xEF25FE,0);
    m.Write16(0xE80000,0x1357);m.Write16(0xF00000,0x2468);m.Write16(0xF2FFFE,0xBDEF);
    if(m.Read16(0xE80000)!=0x1357||m.Read16(0xF00000)!=0x2468||m.Read16(0xF2FFFE)!=0xBDEF)
        throw std::runtime_error("Alpha pre-RAM and post-video private state alias");
    m.Write16(0xE80000,0);m.Write16(0xF00000,0);m.Write16(0xF2FFFE,0);
    m.Reset();
    if(auto path=std::getenv("ALPHA_FRAME_ADDRESS_CHECK")){
        const auto vectors=read(path);
        auto get=[](const uint8_t *p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);};
        if(vectors.size()<12||!std::equal(vectors.begin(),vectors.begin()+8,"ALPFRAME")||
           vectors.size()!=12+size_t(get(vectors.data()+8))*16)
            throw std::runtime_error("Wrong Alpha frame-address fixture");
        auto &c=m.cpu;unsigned checks=0;
        for(unsigned n=0;n<get(vectors.data()+8);++n){
            const auto *v=vectors.data()+12+n*16;
            c.d[0]=get(v+4);c.a[0]=0xCCAA11;c.a[4]=0xFF9000;
            c.a[5]=0xFF8000;c.a[6]=0xFFA200;c.a[7]=0xFF7000;c.SetSR(0x2700);c.pc=0x1AA22;
            m.Write16(c.a[6]+0x28,get(v));m.Write8(0xFF0000+get(v)+0xA3,get(v+8));
            m.Write16(c.a[7],0x00AB);m.Write16(c.a[7]+2,0xCDEE);
            for(unsigned steps=0;c.pc!=0xABCDEE&&steps<32;++steps)c.Run(c.cycles+1,M68K::Mode::Native);
            const uint32_t stored=m.Read16(0xFFA220)|(uint32_t(m.Read16(0xFFA222))<<16);
            const uint32_t expectedD0=(get(v+4)&0xFFFF0000)|(((get(v+4)&0xFF00)|get(v+8))*4&65535);
            if(c.pc!=0xABCDEE||c.a[7]!=0xFF7004||c.a[0]!=get(v+12)||stored!=get(v+12)||c.d[0]!=expectedD0)
                throw std::runtime_error("Native Alpha frame address differs from the original MIPS routine");
            ++checks;
        }
        if(c.interpreted)throw std::runtime_error("Frame-address check interpreted code");
        std::printf("Original Alpha indexed frame address: %u/%u native cases passed; interpreters=0.\n",checks,checks);
        failureMachine=nullptr;return 0;
    }
    if(auto path=std::getenv("ALPHA_KERNEL_CHECK")){
        const auto vectors=read(path);
        auto get=[](const uint8_t *p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);};
        if(vectors.size()<12||!std::equal(vectors.begin(),vectors.begin()+8,"ALPTASK1")||
           vectors.size()!=12+size_t(get(vectors.data()+8))*16||
           !std::equal(rom.program.begin()+0x880,rom.program.begin()+0x886,
                       std::array<uint8_t,6>{0x48,0xE7,0x80,0x00,0x30,0x09}.begin()))
            throw std::runtime_error("Wrong Alpha task-kernel fixture");
        auto &c=m.cpu;unsigned checks=0;
        for(unsigned n=0;n<get(vectors.data()+8);++n)for(unsigned flags=0;flags<32;++flags){
            const auto *v=vectors.data()+12+n*16;const unsigned slot=get(v);
            for(unsigned i=0;i<64;++i)m.Write16(0x663800+i*2,uint16_t(0x7100+i));
            c.d[0]=get(v+8);c.d[1]=get(v+12);c.a[0]=get(v+4);c.a[1]=0xFF0000+slot*0x20;
            c.a[7]=0xFF7000;c.SetSR(0x2700|flags);c.pc=0x880;
            m.Write16(c.a[7],0x00AB);m.Write16(c.a[7]+2,0xCDEE);
            for(unsigned steps=0;c.pc!=0xABCDEE&&steps<8;++steps)
                c.Run(c.cycles+1,M68K::Mode::Native);
            if(c.pc!=0xABCDEE||c.a[7]!=0xFF7004||c.d[0]!=get(v+8)||c.d[1]!=get(v+12)||
               c.a[0]!=get(v+4)||c.a[1]!=0xFF0000+slot*0x20)
                throw std::runtime_error("Alpha task kernel damaged its caller");
            for(unsigned i=0;i<64;++i){
                uint16_t expected=0x7100+i;
                if(i/4==slot)expected=i%4<2?0:i%4==2?uint16_t(get(v+4)>>16):uint16_t(get(v+4));
                if(m.Read16(0x663800+i*2)!=expected)
                    throw std::runtime_error("Alpha native task slot differs from original allocation");
            }
            ++checks;
        }
        if(c.interpreted)throw std::runtime_error("Task kernel interpreted code");
        std::printf("Original Alpha task allocation: %u/%u native cases passed; interpreters=0.\n",checks,checks);
        failureMachine=nullptr;return 0;
    }
    std::vector<uint8_t> hooks(rom.program.size()/2);hooks[0x800/2]=1;hooks[0]=1;
    for(unsigned pc=0xA00;pc<0xA80;pc+=2)hooks[pc/2]=1;
    ServiceTrace trace{&m,{}};
    if(auto text=std::getenv("ALPHA_TRACE_PC")){
        std::istringstream in(text);uint32_t at;
        while(in>>std::hex>>at){if(at>=rom.program.size()||(at&1))throw std::runtime_error("Bad diagnostic PC");hooks[at/2]=1;}
        trace.from=std::getenv("ALPHA_TRACE_FROM")?std::stoull(std::getenv("ALPHA_TRACE_FROM")):600;
        trace.to=std::getenv("ALPHA_TRACE_TO")?std::stoull(std::getenv("ALPHA_TRACE_TO")):trace.from+2;
    }
    m.cpu.ownHooked=hooks.data();m.cpu.ownHookedSize=rom.program.size();m.cpu.ownContext=&trace;
    m.cpu.ownHook=[](M68K &cpu,uint32_t pc){
        auto &t=*static_cast<const ServiceTrace*>(cpu.ownContext);auto &m=*t.machine;
        if(pc==0||(pc>=0xA00&&pc<0xA80)){failureTrace();std::exit(86);}
        if(pc!=0x800&&m.frame>=t.from&&m.frame<t.to&&t.lines++<200)
            std::fprintf(stderr,"ALPHA_PC frame=%llu pc=%06x mode=%04x/%04x d0=%08x a0=%08x a4=%08x a5=%08x a6=%08x sp=%08x actor=%04x/%04x/%04x%04x\n",
                static_cast<unsigned long long>(m.frame),pc,m.Read16(0xFF8000),m.Read16(0xFF8004),cpu.d[0],cpu.a[0],cpu.a[4],cpu.a[5],cpu.a[6],cpu.a[7],
                m.Read16(cpu.a[6]),m.Read16(cpu.a[6]+8),m.Read16(cpu.a[6]+0x20),m.Read16(cpu.a[6]+0x22));
        if(pc==0xAA46&&m.frame>=900&&((cpu.d[0]&65535)>10||(cpu.d[0]&1))){
            std::fprintf(stderr,"ALPHA_INVALID_SPRITE_TYPE d0=%08x a0=%08x a6=%08x frame=%llu\n",cpu.d[0],cpu.a[0],cpu.a[6],static_cast<unsigned long long>(m.frame));
            failureTrace();std::exit(87);
        }
        if(pc==0x800){
            uint32_t ret=(uint32_t(m.Read16(cpu.a[7]))<<16)|m.Read16(cpu.a[7]+2);
            if(t.callers.insert(ret).second){
                std::fprintf(stderr,"ALPHA_SERVICE frame=%llu return=%06x d0=%08x a0=%08x a5=%08x\n",
                    static_cast<unsigned long long>(m.frame),ret,cpu.d[0],cpu.a[0],cpu.a[5]);
                std::fflush(stderr);
            }
        }
        return false;
    };
    unsigned frames=600;
    if(auto value=std::getenv("ALPHA_FRAMES"))frames=std::stoul(value);
    const auto began=std::chrono::steady_clock::now();
    std::map<unsigned,std::array<uint16_t,2>> inputs;
    if(auto path=std::getenv("ALPHA_INPUTS")){
        std::ifstream file(path);if(!file)throw std::runtime_error("Missing Alpha input trace");
        std::string line;unsigned tick,p1,p2;
        while(std::getline(file,line)){
            if(line.empty()||line[0]=='#')continue;std::istringstream row(line);
            if(!(row>>tick>>std::hex>>p1>>p2)||p1>0xFFF||p2>0xFFF)
                throw std::runtime_error("Invalid Alpha input trace");
            inputs[tick]={uint16_t(p1),uint16_t(p2)};
        }
    }
    std::unique_ptr<Machine> reference;
    std::unique_ptr<alpha::Ro3Resources> referenceResources;
    if(std::getenv("ALPHA_COMPARE_REFERENCE")){
        if(diagnostic)throw std::runtime_error("Reference comparison requires strict-native primary execution");
        reference=std::make_unique<Machine>(rom);
        reference->cpuMode=M68K::Mode::Blocks;reference->soundMode=Z80::Mode::Blocks;
        referenceResources=std::make_unique<alpha::Ro3Resources>(*reference,assets/"tables",alpha::ResourceProfile::Alpha());
        reference->Reset();
    }
    for(unsigned n=0;n<frames;++n){
        // Real input edges only; no guest-memory writes to force a scene.
        if(inputs.empty())m.players[0]=(n>=360&&n<363)?0x400:(n>=430&&n<433)?0x10:0;
        else if(auto input=inputs.find(n);input!=inputs.end()){
            m.players[0]=input->second[0];m.players[1]=input->second[1];
        }
        if(std::getenv("ALPHA_PALETTE_ORACLE"))m.video.CopyPalette();
        m.RunFrame();resources.AudioFrame();
        if(reference){
            std::copy(std::begin(m.players),std::end(m.players),std::begin(reference->players));
            reference->RunFrame();referenceResources->AudioFrame();
            if(state(m,resources)!=state(*reference,*referenceResources)||m.audio!=reference->audio||
               m.PictureWidth()!=reference->PictureWidth()||
               !std::equal(m.Picture(),m.Picture()+m.PictureWidth()*224,reference->Picture()))
                throw std::runtime_error("Native Alpha/reference state, picture or audio differs at frame "+std::to_string(n));
            reference->audio.clear();
        }
        m.audio.clear();
        if(n%60==0){
            std::set<uint32_t> colours(m.Picture(),m.Picture()+m.PictureWidth()*224);
            std::printf("frame=%u pc=%06x colours=%zu lists=%llu tiles=%llu missing=%llu cpu_interpreted=%llu sound_interpreted=%llu\n",
                n,m.cpu.pc,colours.size(),static_cast<unsigned long long>(resources.lists),
                static_cast<unsigned long long>(resources.tiles),static_cast<unsigned long long>(resources.missing),
                static_cast<unsigned long long>(m.cpu.interpreted),static_cast<unsigned long long>(m.soundCpu.interpreted));
            std::fflush(stdout);picture(m,output/("frame_"+std::to_string(n)+".ppm"));
            auto raw=[&](const auto &data,const char *name){
                std::ofstream file(output/("frame_"+std::to_string(n)+"_"+name),std::ios::binary);
                file.write(reinterpret_cast<const char*>(std::data(data)),std::size(data)*sizeof(data[0]));
            };
            raw(m.ram,"ram.bin");raw(m.videoRam,"vram.bin");raw(m.objectRam,"objects.bin");
            raw(m.extraRam,"kernel.bin");
            raw(m.cpsA,"cpsa.bin");raw(m.cpsB,"cpsb.bin");
        }
    }
    if(reference)std::printf("Original Alpha block-reference: %u/%u frame states, pictures and audio outputs match.\n",frames,frames);
    auto bytes=state(m,resources);std::ofstream dump(output/"state.bin",std::ios::binary);
    dump.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
    if(std::getenv("ALPHA_RESTORE_CHECK")){
        Machine cold(rom);cold.cpuMode=M68K::Mode::Native;cold.soundMode=Z80::Mode::Native;
        alpha::Ro3Resources restored(cold,assets/"tables",alpha::ResourceProfile::Alpha());
        cold.Reset();Archive load(bytes,false);cold.Serialize(load);restored.Serialize(load);
        if(!load.Ok()||state(cold,restored)!=bytes)throw std::runtime_error("Alpha cold restore differs");
        for(unsigned n=0;n<120;++n){
            m.players[0]=cold.players[0]=n<30?0x11:0;m.players[1]=cold.players[1]=0;
            m.RunFrame();resources.AudioFrame();cold.RunFrame();restored.AudioFrame();
            if(m.audio!=cold.audio||m.PictureWidth()!=cold.PictureWidth()||
               !std::equal(m.Picture(),m.Picture()+m.PictureWidth()*224,cold.Picture()))
                throw std::runtime_error("Alpha restore/replay picture or audio differs");
            m.audio.clear();cold.audio.clear();
            if(state(m,resources)!=state(cold,restored))throw std::runtime_error("Alpha restore/replay state differs");
        }
        if(cold.cpu.interpreted||cold.soundCpu.interpreted)throw std::runtime_error("Alpha cold replay interpreted code");
        std::printf("Original Alpha cold restore and 120 native replay frames: identical state, picture and audio.\n");
    }
    if(std::getenv("ALPHA_REPORT_TASKS"))failureTrace();
    auto targets=[&](auto entries,const char *name){
        std::sort(entries.begin(),entries.end());entries.erase(std::unique(entries.begin(),entries.end()),entries.end());
        std::ofstream file(output/name);file<<std::hex;
        for(auto pc:entries)file<<pc<<'\n';
    };
    targets(m.cpu.newEntries,"main_targets.txt");targets(m.soundCpu.newEntries,"sound_targets.txt");
    const double seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-began).count();
    std::printf("trace_frames=%u wall_seconds=%.6f native=%d\n",frames,seconds,!diagnostic);
    failureMachine=nullptr;
    if(!diagnostic&&(m.cpu.interpreted||m.soundCpu.interpreted))return 3;
    return 0;
} catch(const std::exception &e){failureMachine=nullptr;std::fprintf(stderr,"%s\n",e.what());return 2;}
