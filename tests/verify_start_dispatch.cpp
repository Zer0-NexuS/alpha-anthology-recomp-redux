#include "native.h"
#include "game.h"
#include "../video/native.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <vector>

namespace cps2recomp {
extern const NativeCode k_hyper_max_NativeCode;
Game &TheGame() { static Game game; return game; }
namespace native_video {
bool IsVideoRegister(uint32_t) { std::abort(); }
}
void NativeVideo::GameWrites(M68K &,uint32_t,uint16_t,bool) { std::abort(); }
}

struct BoardMemory final : cps2recomp::M68KBus {
    std::vector<uint8_t> program;
    std::array<uint8_t, 0x10000> ram{};
    uint8_t Read8(uint32_t addr) override {
        addr &= 0xffffff;
        if (addr < program.size()) return program[addr];
        if (addr >= 0xff0000) return ram[addr & 0xffff];
        return 0;
    }
    uint16_t Read16(uint32_t addr) override {
        return (uint16_t(Read8(addr)) << 8) | Read8(addr + 1);
    }
    uint16_t Fetch16(uint32_t addr) override { return Read16(addr); }
    void Write8(uint32_t addr,uint8_t value) override {
        if ((addr & 0xffffff) >= 0xff0000) ram[addr & 0xffff] = value;
    }
    void Write16(uint32_t addr,uint16_t value) override {
        Write8(addr,uint8_t(value >> 8));
        Write8(addr+1,uint8_t(value));
    }
};

int main(int argc,char **argv) {
    if (argc != 2) return 2;
    BoardMemory memory;
    std::ifstream rom(argv[1], std::ios::binary);
    memory.program.assign(std::istreambuf_iterator<char>(rom),{});
    if (memory.program.size()!=0x400000) return 2;
    const auto &code=cps2recomp::k_hyper_max_NativeCode;
    constexpr std::array<uint32_t,7> target{0x102c0,0x102c8,0x102c8,0x102c8,0x10310,0x10332,0x10388};
    for (unsigned mode=0;mode<target.size();++mode) {
        cps2recomp::M68K cpu(memory);
        cpu.nativeCode=&code;
        cpu.rom=cpu.opcodes=memory.program.data();
        cpu.romSize=uint32_t(memory.program.size());
        cpu.ram=memory.ram.data();
        cpu.pc=0x102a0;
        cpu.a[5]=0xff8000;
        cpu.a[7]=0xfffffc;
        memory.ram[0x4201]=uint8_t(mode);
        for (unsigned block=0;block<8 && cpu.pc!=target[mode];++block)
            cpu.Run(cpu.cycles+1,cps2recomp::M68K::Mode::Native);
        if (cpu.pc!=target[mode] || cpu.interpreted) {
            std::cerr << "Unexpected mode " << mode << " next PC 0x" << std::hex << cpu.pc << '\n';
            return 1;
        }
        const auto *block=std::lower_bound(code.entries,code.entries+code.entryCount,target[mode],
            [](const auto &entry,uint32_t address){return entry.address<address;});
        if (block==code.entries+code.entryCount || block->address!=target[mode]) return 1;
        std::cout << "Mode " << mode << " dispatches to native 0x" << std::hex << cpu.pc << std::dec << '\n';
        if (mode==0) {
            cpu.Run(cpu.cycles+1,cps2recomp::M68K::Mode::Native);
            if (cpu.pc!=0x349c || cpu.interpreted) return 1;
            std::cout << "Native branch 0x0102C0 transfers control to 0x00349C\n";
        }
    }
}
