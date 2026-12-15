// Native 1.71 sound code versus the reference Z80, including EI interrupt delay.
#include "../third_party/cps2recomp/runtime/native_z80.h"
#include "../third_party/cps2recomp/runtime/state.h"
#include <array>
#include <cstdio>
#include <fstream>
#include <vector>
using namespace cps2recomp;
struct Bus final : Z80Bus {
    std::vector<uint8_t> program;
    std::array<uint8_t, 0x10000> memory = {};
    std::vector<uint32_t> writes;
    uint8_t bank = 0;
    uint8_t Read(uint16_t at) override {
        if (at < 0x8000) return program[at];
        if (at < 0xC000) { size_t p = 0x8000 + bank * 0x4000 + at - 0x8000; return p < program.size() ? program[p] : 0xFF; }
        if (at == 0xD007) return 0x80;
        return memory[at];
    }
    void Write(uint16_t at, uint8_t value) override {
        if (at == 0xD003) bank = value & 15;
        else if (at >= 0xD000 && at <= 0xD002) writes.push_back((uint32_t(at) << 8) | value);
        else memory[at] = value;
    }
};
std::vector<uint8_t> state(Z80 &cpu) { std::vector<uint8_t> b; Archive a(b, true); cpu.Serialize(a); return b; }
int main(int argc, char **argv) {
    if (argc != 2) return 2;
    Bus a, b;
    std::ifstream f(argv[1], std::ios::binary | std::ios::ate);
    if (!f) return 2;
    a.program.resize(static_cast<size_t>(f.tellg())); f.seekg(0);
    f.read(reinterpret_cast<char *>(a.program.data()), a.program.size()); if (!f) return 2;
    b.program = a.program;
    Z80 native(a), reference(b); native.Reset(); reference.Reset();
    unsigned checkpoints = 0;
    uint64_t nextInterrupt = 32000;
    for (unsigned line = 0; line < 12000; ++line) {
        // Exact 8 MHz / 32,000 = 250 Hz IRQ source, split at its deadline.
        const uint64_t until = (line + 1) * 512ull;
        if (nextInterrupt <= until) {
            native.Run(nextInterrupt, Z80::Mode::Native);
            reference.Run(nextInterrupt, Z80::Mode::Blocks);
            native.RaiseInterrupt(); reference.RaiseInterrupt();
            nextInterrupt += 32000;
        }
        native.Run(until, Z80::Mode::Native);
        reference.Run(until, Z80::Mode::Blocks);
        if (state(native) != state(reference) || a.memory != b.memory || a.bank != b.bank || a.writes != b.writes) {
            std::fprintf(stderr, "SOUND_REFERENCE_MISMATCH line=%u pc=%04X/%04X clocks=%llu/%llu\n", line,
                native.pc, reference.pc, (unsigned long long)native.cycles, (unsigned long long)reference.cycles);
            return 4;
        }
        ++checkpoints;
    }
    std::printf("Sound CPU check: %u/%u checkpoints match; native interpreted=%llu; chip writes=%zu.\n",
                checkpoints, checkpoints, (unsigned long long)native.interpreted, a.writes.size());
    return native.interpreted ? 3 : 0;
}
