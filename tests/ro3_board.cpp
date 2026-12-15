// Headless native board bring-up. Development evidence, not a released game.
#include "../src/ro3_resources.h"
#include "../src/ro3_program.h"
#include "../third_party/cps2recomp/runtime/game.h"
#include "../third_party/cps2recomp/runtime/native_z80.h"
#include <cstdio>
#include <fstream>
#include <set>
#include <stdexcept>
#include <cstdlib>
#include <sstream>

namespace cps2recomp {
Game &TheGame() { static Game g; return g; }
}
using namespace cps2recomp;
std::vector<uint8_t> read(const std::filesystem::path &p) {
    std::ifstream f(p, std::ios::binary | std::ios::ate);
    if (!f) throw std::runtime_error("Missing file: " + p.string());
    auto size = f.tellg(); f.seekg(0);
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    f.read(reinterpret_cast<char *>(bytes.data()), size);
    if (!f) throw std::runtime_error("Incomplete file"); return bytes;
}
void picture(Machine &m, const std::filesystem::path &p) {
    std::ofstream out(p, std::ios::binary);
    out << "P6\n" << m.PictureWidth() << " 224\n255\n";
    for (int i = 0; i < m.PictureWidth() * 224; ++i) {
        uint32_t c = m.Picture()[i];
        char rgb[] = {char(c), char(c >> 8), char(c >> 16)}; out.write(rgb, 3);
    }
}
std::vector<uint8_t> state(Machine &m, alpha::Ro3Resources &resources) {
    std::vector<uint8_t> bytes;
    Archive ar(bytes, true); m.Serialize(ar); resources.Serialize(ar);
    if (!ar.Ok()) throw std::runtime_error("Snapshot write failed");
    return bytes;
}
void restore(Machine &m, alpha::Ro3Resources &resources, std::vector<uint8_t> bytes) {
    Archive ar(bytes, false); m.Serialize(ar); resources.Serialize(ar);
    if (!ar.Ok() || !ar.AtEnd()) throw std::runtime_error("Snapshot read failed");
    m.audio.clear();
}
void replayCheck(Machine &m, alpha::Ro3Resources &resources) {
    auto before = state(m, resources);
    struct Frame { std::vector<uint8_t> state; std::vector<uint32_t> pixels; std::vector<int16_t> audio; };
    std::vector<Frame> expected;
    for (unsigned n = 0; n < 30; ++n) {
        m.RunFrame();
        resources.AudioFrame();
        expected.push_back({state(m, resources), {m.Picture(), m.Picture() + m.PictureWidth()*224}, std::move(m.audio)});
        m.audio.clear();
    }
    restore(m, resources, before);
    for (unsigned n = 0; n < expected.size(); ++n) {
        m.RunFrame();
        resources.AudioFrame();
        auto &e = expected[n];
        if (state(m, resources) != e.state || m.audio != e.audio ||
            !std::equal(e.pixels.begin(), e.pixels.end(), m.Picture()))
            throw std::runtime_error("Snapshot replay mismatch at offset " + std::to_string(n));
        m.audio.clear();
    }
    restore(m, resources, before);
    std::puts("Snapshot replay: 30/30 state, picture and audio outputs match exactly.");
}
int main(int argc, char **argv) try {
    if (argc != 5) { std::fprintf(stderr, "usage: ro3-board program.bin ext_a04000.bin assets output\n"); return 2; }
    std::filesystem::path assets = argv[3], output = argv[4];
    const bool upper=std::getenv("ALPHA_CHECK_GAME") && std::string(std::getenv("ALPHA_CHECK_GAME"))=="upper";
    const bool gold=std::getenv("ALPHA_CHECK_GAME") && std::string(std::getenv("ALPHA_CHECK_GAME"))=="alpha2gold";
    const bool hyper=std::getenv("ALPHA_CHECK_GAME") && std::string(std::getenv("ALPHA_CHECK_GAME"))=="hyper";
    const auto profile=hyper?alpha::ResourceProfile::Hyper():gold?alpha::ResourceProfile::Gold():upper?alpha::ResourceProfile::Upper():alpha::ResourceProfile{};
    std::filesystem::create_directories(output);
    RomSet rom;
    rom.program = read(argv[1]); rom.opcodes = rom.program;
    rom.graphics = read(assets / "graphics.bin");
    if(!hyper){rom.soundProgram = read(assets / "sound_program.bin");rom.samples = read(assets / "samples.bin");}
    if (!HasZ80Code()) throw std::runtime_error("Native sound code is required");
    auto machine = std::make_unique<Machine>(rom);
    auto &m = *machine;
    const uint32_t extraBase=hyper?0x940000:0xA00000;
    RomSet extra; extra.program.resize(0xF00000-extraBase, 0xFF);
    auto external = read(argv[2]);
    const size_t offset=upper||gold||hyper?0:0x4000;
    if(external.size()>extra.program.size()-offset)throw std::runtime_error("External program exceeds mapping");
    std::copy(external.begin(), external.end(), extra.program.begin()+offset);
    if(!upper&&!gold&&!hyper)alpha::correctRo3ExtraProgram(extra.program);
    extra.opcodes = extra.program;
    m.SetExtraProgram(&extra, extraBase);
    // Development-only oracle for validating recovered programs before AOT.
    // This option is deliberately absent from the shipped frontend.
    const bool diagnostic=std::getenv("ALPHA_CHECK_DIAGNOSTIC_BLOCKS")!=nullptr;
    m.cpuMode = diagnostic?M68K::Mode::Blocks:M68K::Mode::Native;
    m.soundMode = diagnostic?Z80::Mode::Blocks:Z80::Mode::Native;
    m.Reset();
    alpha::Ro3Resources resources(m, assets / "tables",profile);
    struct Trace {Machine *machine;unsigned long long tick;};
    Trace trace{&m,0};std::vector<uint8_t> hookMap;
    if(auto pcs=std::getenv("ALPHA_CHECK_TRACE_PC")) {
        if(!diagnostic)throw std::runtime_error("PC tracing requires diagnostic mode");
        trace.tick=std::stoull(std::getenv("ALPHA_CHECK_TRACE_OBJECTS")?std::getenv("ALPHA_CHECK_TRACE_OBJECTS"):"0");
        hookMap.resize(rom.program.size()/2);std::istringstream in(pcs);uint32_t pc;
        while(in>>std::hex>>pc){if(pc>=rom.program.size()||(pc&1))throw std::runtime_error("Invalid trace PC");hookMap[pc/2]=1;}
        m.cpuMode=M68K::Mode::Interpreter;
        m.cpu.ownHooked=hookMap.data();m.cpu.ownHookedSize=rom.program.size();m.cpu.ownContext=&trace;
        m.cpu.ownHook=[](M68K &cpu,uint32_t pc){
            auto &t=*static_cast<const Trace*>(cpu.ownContext);
            if(t.machine->frame==t.tick){
                std::fprintf(stderr,"TRACE_PC %06x ",pc);
                for(unsigned r=0;r<8;++r)std::fprintf(stderr,"r%u=%08x/%08x ",r,cpu.d[r],cpu.a[r]);
                std::fprintf(stderr,"\nACTOR ");
                for(unsigned i=0;i<20;++i)std::fprintf(stderr,"%04x ",t.machine->Read16(cpu.a[6]+i*2));
                std::fprintf(stderr,"\nSTACK ");
                for(unsigned i=0;i<8;++i)std::fprintf(stderr,"%04x ",t.machine->Read16(cpu.a[7]+i*2));
                std::fprintf(stderr,"\n");
            }
            return false;
        };
    }
    if(auto value=std::getenv("ALPHA_CHECK_TRACE_OBJECTS")) {
        const auto tick=std::stoull(value);auto original=m.resourceWrite;
        const uint32_t watched=std::getenv("ALPHA_CHECK_TRACE_ADDRESS")?std::stoul(std::getenv("ALPHA_CHECK_TRACE_ADDRESS"),nullptr,16):0;
        m.resourceWrite=[&m,tick,watched,original](uint32_t at,uint16_t value,uint16_t mask){
            if(watched && at>=watched && at<watched+4 && m.frame<=tick){
                std::fprintf(stderr,"WATCH_WRITE tick=%llu pc=%06x at=%06x value=%04x mask=%04x ",
                    (unsigned long long)m.frame,m.cpu.pc,at,value,mask);
                for(unsigned r=0;r<8;++r)std::fprintf(stderr,"r%u=%08x/%08x ",r,m.cpu.d[r],m.cpu.a[r]);
                std::fprintf(stderr,"\n");
            }
            if(m.frame==tick && at>=0x700000 && at<0x710000 && (at&0x7FFF)<0x40)
                std::fprintf(stderr,"OBJECT_WRITE tick=%llu pc=%06x at=%06x value=%04x mask=%04x\n",
                    (unsigned long long)m.frame,m.cpu.pc,at,value,mask);
            if(m.frame==tick && at>=0x700000 && at<0x710000 && (at&0x7FFF)==0x20) {
                for(unsigned r=0;r<8;++r)std::fprintf(stderr,"r%u=%08x/%08x ",r,m.cpu.d[r],m.cpu.a[r]);
                std::fprintf(stderr,"\nFRAME_WORDS ");
                for(unsigned i=0;i<12;++i)std::fprintf(stderr,"%04x ",m.Read16(m.cpu.a[0]-16+i*2));
                std::fprintf(stderr,"\n");
            }
            return original(at,value,mask);
        };
    }
    std::unique_ptr<Machine> reference;
    std::unique_ptr<alpha::Ro3Resources> referenceResources;
    if (std::getenv("ALPHA_CHECK_REFERENCE")) {
        reference = std::make_unique<Machine>(rom);
        reference->SetExtraProgram(&extra, extraBase);
        reference->cpuMode = M68K::Mode::Blocks; reference->soundMode = Z80::Mode::Blocks;
        reference->Reset();
        referenceResources = std::make_unique<alpha::Ro3Resources>(*reference, assets / "tables",profile);
    }
    std::map<unsigned, std::array<uint16_t, 2>> inputs;
    if (auto path = std::getenv("ALPHA_CHECK_INPUTS")) {
        std::ifstream file(path); if (!file) throw std::runtime_error("Missing input script");
        unsigned frame, p1, p2; std::string line;
        while (std::getline(file, line)) {
            if (line.empty() || line[0] == '#') continue;
            std::istringstream row(line);
            if (!(row >> frame >> std::hex >> p1 >> p2) || p1 > 0xFFFF || p2 > 0xFFFF)
                throw std::runtime_error("Invalid input script");
            inputs[frame] = {uint16_t(p1), uint16_t(p2)};
        }
    }
    unsigned frames = 1800;
    if (auto count = std::getenv("ALPHA_CHECK_FRAMES")) frames = std::stoul(count);
    std::ofstream sound(output / "audio.s16le", std::ios::binary);
    for (unsigned n = 0; n < frames; ++n) {
        if (auto i = inputs.find(n); i != inputs.end()) {
            m.players[0] = i->second[0]; m.players[1] = i->second[1];
        }
        if (n == 2200) replayCheck(m, resources);
        m.RunFrame();
        resources.AudioFrame();
        if (reference) {
            reference->players[0] = m.players[0]; reference->players[1] = m.players[1];
            reference->RunFrame();
            referenceResources->AudioFrame();
            auto actual = state(m, resources), expected = state(*reference, *referenceResources);
            if (actual != expected || m.audio != reference->audio ||
                !std::equal(m.Picture(), m.Picture() + m.PictureWidth()*224, reference->Picture())) {
                size_t first = 0; while (first < actual.size() && first < expected.size() && actual[first] == expected[first]) ++first;
                std::fprintf(stderr,"BOARD_REFERENCE_MISMATCH frame=%u pc=%06X/%06X state_byte=%zu sizes=%zu/%zu audio=%d\n",
                    n,m.cpu.pc,reference->cpu.pc,first,actual.size(),expected.size(),int(m.audio==reference->audio));
                return 4;
            }
            reference->audio.clear();
        }
        sound.write(reinterpret_cast<const char *>(m.audio.data()), m.audio.size() * sizeof(int16_t));
        m.audio.clear();
        if (n % 60 == 0) {
            std::set<uint32_t> colours(m.Picture(), m.Picture() + m.PictureWidth() * 224);
            std::printf("frame=%u pc=%06x colours=%zu lists=%llu tiles=%llu missing=%llu clipped=%llu interpreted=%llu\n",
                n, m.cpu.pc, colours.size(), (unsigned long long)resources.lists, (unsigned long long)resources.tiles,
                (unsigned long long)resources.missing, (unsigned long long)resources.truncated, (unsigned long long)m.cpu.interpreted);
            std::fflush(stdout);
            char name[64]; std::snprintf(name, sizeof(name), "frame_%04u.ppm", n); picture(m, output / name);
        }
    }
    if (auto path=std::getenv("ALPHA_CHECK_STATE_DUMP")) {
        auto bytes=state(m,resources); std::ofstream file(path,std::ios::binary);
        file.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
    }
    if (diagnostic) {
        std::puts("Diagnostic block run only; this is NOT native execution evidence.");
        return 0;
    }
    if (m.cpu.interpreted || m.soundCpu.interpreted) return 3;
    if (reference) std::printf("Board reference: %u/%u frame states, pictures and audio outputs match.\n", frames, frames);
    std::puts("Native board trace complete; visual/audio accuracy require comparison.");
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 2; }
