// CPU execution check only. This bus has no video, audio, or platform services.
#include "native.h"
#include "../src/ro3_program.h"
#include "game.h"
#include "../video/native.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <vector>

using namespace cps2recomp;

namespace cps2recomp {
Game &TheGame() { static Game game; return game; }
void NativeVideo::GameWrites(M68K &, uint32_t, uint16_t, bool) { std::abort(); }
namespace native_video { bool IsVideoRegister(uint32_t) { return false; } }
}

struct TestBus final : M68KBus {
    std::vector<uint8_t> memory = std::vector<uint8_t>(0x1000000);
    uint8_t Read8(uint32_t at) override { return memory[at & 0xffffff]; }
    uint16_t Read16(uint32_t at) override { return (Read8(at) << 8) | Read8(at + 1); }
    uint16_t Fetch16(uint32_t at) override { return Read16(at); }
    void Write8(uint32_t at, uint8_t value) override { memory[at & 0xffffff] = value; }
    void Write16(uint32_t at, uint16_t value) override { Write8(at, value >> 8); Write8(at + 1, value); }
    void load(const char *path, size_t at, size_t expected) {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file || file.tellg() != static_cast<std::streamoff>(expected) || at + expected > memory.size()) {
            std::fprintf(stderr, "unexpected execution-check input: %s\n", path); std::exit(2);
        }
        file.seekg(0); file.read(reinterpret_cast<char *>(memory.data() + at), expected);
        if (!file) std::exit(2);
    }
};

int main(int argc, char **argv) {
    if (argc != 3) { std::fprintf(stderr, "usage: execution-check program.bin ext_a04000.bin\n"); return 2; }
    TestBus bus;
    bus.load(argv[1], 0, 0x400000);
    std::fill(bus.memory.begin()+0xA00000,bus.memory.begin()+0xF00000,0xFF);
    bus.load(argv[2], 0xa04000, 458036);
    alpha::correctRo3ExtraProgram(std::span<uint8_t>(bus.memory).subspan(0xA00000,0x500000));
    M68K cpu(bus);
    cpu.rom = cpu.opcodes = bus.memory.data(); cpu.romSize = 0x400000;
    cpu.ram = bus.memory.data() + 0xff0000;
    cpu.Reset(true);
    TestBus referenceBus;
    referenceBus.memory = bus.memory;
    M68K reference(referenceBus);
    reference.rom = reference.opcodes = referenceBus.memory.data(); reference.romSize = 0x400000;
    reference.ram = referenceBus.memory.data() + 0xff0000;
    reference.Reset(true);
    auto compare = [&](unsigned frame, const char *phase) {
        if (cpu.pc != reference.pc || cpu.SR() != reference.SR() || cpu.otherSP != reference.otherSP ||
            cpu.cycles != reference.cycles || std::memcmp(cpu.d, reference.d, sizeof(cpu.d)) ||
            std::memcmp(cpu.a, reference.a, sizeof(cpu.a)) || bus.memory != referenceBus.memory) {
            std::fprintf(stderr, "REFERENCE_MISMATCH frame=%u phase=%s pc=%06x/%06x cycles=%llu/%llu sr=%04x/%04x\n",
                         frame, phase, cpu.pc, reference.pc, (unsigned long long)cpu.cycles,
                         (unsigned long long)reference.cycles, cpu.SR(), reference.SR());
            std::exit(4);
        }
    };
    for (unsigned frame = 0; frame < 120; frame++) {
        cpu.SetInterruptLevel(0);
        cpu.Run(frame * 268288ull + 240 * 1024, M68K::Mode::Native);
        reference.SetInterruptLevel(0);
        reference.Run(frame * 268288ull + 240 * 1024, M68K::Mode::Blocks);
        compare(frame, "active");
        cpu.SetInterruptLevel(2);
        cpu.Run((frame + 1) * 268288ull, M68K::Mode::Native);
        reference.SetInterruptLevel(2);
        reference.Run((frame + 1) * 268288ull, M68K::Mode::Blocks);
        compare(frame, "blanking");
        if (frame % 10 == 0) {
            std::printf("frame=%u pc=%06x cycles=%llu interpreted=%llu\n", frame, cpu.pc,
                        (unsigned long long)cpu.cycles, (unsigned long long)cpu.interpreted);
            std::fflush(stdout);
        }
    }
    if (cpu.interpreted) return 3;
    std::printf("CPU-only check: 240 reference checkpoints matched, native interpreted=0; graphics/audio/game behavior unverified.\n");
}
