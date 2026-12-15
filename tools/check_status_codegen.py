#!/usr/bin/env python3
"""Compare emitted status-transfer code with the reference CPU on actual opcodes."""
import argparse
import json
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'third_party/cps2recomp/tools'))
import m68k
import recomp

CASES = ['40e7', '40c0', '44df', '44ef000c', '44fc001f', '46df',
         '46fc2700', '007c001f', '027ca700', '0a7c001f', '4e73']


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--compiler', default='g++')
    ap.add_argument('--work', type=Path, required=True)
    args = ap.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    code = ['#include "native.h"', '#include <array>', '#include <cstdio>', '#include <cstring>', '#include <cstdlib>',
            'using namespace cps2recomp;', 'using namespace cps2recomp::native;',
            '#include "../video/native.h"',
            'namespace cps2recomp { const uint8_t *g_watchMap = nullptr; uint32_t g_watchMapSize = 0;',
            'void RunWatch(M68K &, uint32_t) {}',
            'void NativeVideo::GameWrites(M68K &, uint32_t, uint16_t, bool) { std::abort(); }',
            'namespace native_video { bool IsVideoRegister(uint32_t) { return false; } } }']
    sizes = []
    for index, text in enumerate(CASES):
        raw = bytes.fromhex(text)
        memory = bytes(0x100) + raw + bytes(0x100)
        instruction = m68k.decode(memory, 0x100)
        lines = recomp.directly(instruction, memory, 0x100 + len(raw))
        if lines is None:
            raise ValueError('No direct emission for ' + instruction.text)
        op = int.from_bytes(raw[:2], 'big')
        fetches = len(raw) // 2 + int(op == 0x4e73)
        code += [f'void test_{index}(M68K &c) {{', f'c.cycles += {fetches}u * c.busWait;', *lines, '}']
        sizes.append(len(raw))
    code += ['using Test = void (*)(M68K &);',
             'const Test tests[] = {' + ','.join(f'test_{i}' for i in range(len(CASES))) + '};',
             'const unsigned sizes[] = {' + ','.join(map(str, sizes)) + '};',
             'const char *opcodes[] = {' + ','.join(json.dumps(x) for x in CASES) + '};']
    code.append(r'''
struct Bus final : M68KBus {
    std::array<uint8_t, 0x1000> rom{};
    std::array<uint8_t, 0x10000> ram{};
    uint8_t Read8(uint32_t a) override {
        a &= 0xffffff;
        if(a >= 0xff0000) return ram[a & 0xffff];
        if(a < rom.size()) return rom[a];
        std::fprintf(stderr, "unexpected read %x\n", a); std::abort();
    }
    uint16_t Read16(uint32_t a) override { return (Read8(a) << 8) | Read8(a+1); }
    uint16_t Fetch16(uint32_t a) override { return Read16(a); }
    void Write8(uint32_t a, uint8_t v) override {
        a &= 0xffffff;
        if(a >= 0xff0000) { ram[a & 0xffff] = v; return; }
        std::fprintf(stderr, "unexpected write %x\n", a); std::abort();
    }
    void Write16(uint32_t a,uint16_t v) override { Write8(a,v>>8);Write8(a+1,v); }
};
unsigned nibble(char c) { return c <= '9' ? c-'0' : c-'a'+10; }
void setup(Bus &bus, M68K &c, unsigned form, unsigned flags, unsigned status, unsigned wait) {
    for(size_t i=0;i<bus.ram.size();i++)bus.ram[i]=static_cast<uint8_t>(i*37u+11u);
    for(unsigned i=0;i<sizes[form];i++)bus.rom[0x100+i]=(nibble(opcodes[form][i*2])<<4)|nibble(opcodes[form][i*2+1]);
    c.rom=bus.rom.data();c.opcodes=bus.rom.data();c.romSize=bus.rom.size();c.ram=bus.ram.data();
    c.pc=0x100;c.SetSR(0x2700|flags);c.otherSP=0xff2000;c.a[7]=0xff1000;c.busWait=wait;
    for(unsigned i=0;i<8;i++)c.d[i]=0x87650000u+i*0x103u+flags;
    c.d[0]=status;
    bus.Write16(c.a[7],status);bus.Write16(c.a[7]+12,status);
    bus.Write16(c.a[7]+2,0);bus.Write16(c.a[7]+4,0x200);
}
int main() {
    unsigned passed=0;
    constexpr unsigned statuses[]={0,31,0x2000,0x2700,0xa71f,0xffff,0x0015};
    for(unsigned form=0;form<sizeof(tests)/sizeof(tests[0]);form++)
      for(unsigned flags=0;flags<32;flags++)for(unsigned status:statuses)for(unsigned wait=0;wait<=1;wait++) {
        Bus a,b;M68K reference(a),native(b);
        setup(a,reference,form,flags,status,wait);setup(b,native,form,flags,status,wait);
        reference.cycles += reference.Step();tests[form](native);
        if(reference.pc!=native.pc || reference.SR()!=native.SR() || reference.otherSP!=native.otherSP ||
           reference.cycles!=native.cycles || std::memcmp(reference.d,native.d,sizeof(native.d)) ||
           std::memcmp(reference.a,native.a,sizeof(native.a)) || a.ram!=b.ram) {
          std::fprintf(stderr,"mismatch opcode=%s flags=%x status=%x wait=%u pc=%x/%x sr=%x/%x cycles=%llu/%llu\n",
            opcodes[form],flags,status,wait,reference.pc,native.pc,reference.SR(),native.SR(),
            (unsigned long long)reference.cycles,(unsigned long long)native.cycles);return 1;
        }
        passed++;
      }
    std::printf("{\"passed\":%u,\"opcode_forms\":11,\"compared\":\"registers,status,stack,memory,cycles\"}\n",passed);
}
''')
    source = args.work / 'status_checks.cpp'
    source.write_text('\n'.join(code) + '\n')
    subprocess.run([args.compiler, '-std=c++20', '-O2', '-ffunction-sections', '-fdata-sections',
                    '-I' + str(ROOT / 'third_party/cps2recomp/runtime'), str(source),
                    str(ROOT / 'third_party/cps2recomp/machine/m68k.cpp'),
                    '-Wl,--gc-sections', '-o', str(args.work / 'status_checks')], check=True)
    result = subprocess.run([str(args.work / 'status_checks')], text=True, capture_output=True)
    if result.returncode:
        print(result.stderr, file=sys.stderr, end='')
        result.check_returncode()
    # Exercise the real generator too: multiple status instructions in one
    # routine must compile with its labels, scopes, and dispatch switch.
    fixture = bytearray(1024)
    fixture[4:8] = (0x100).to_bytes(4, 'big')
    fixture[0x100:0x106] = bytes.fromhex('40e744df4e75')
    program = args.work / 'fixture.bin'
    program.write_bytes(fixture)
    entries = args.work / 'entries.txt'
    entries.write_text('000100\n000102\n000104\n')
    gen = args.work / 'gen'
    subprocess.run([sys.executable, str(ROOT / 'third_party/cps2recomp/tools/recomp.py'),
                    '--program', str(program), '--entries', str(entries), '--out', str(gen)], check=True)
    subprocess.run([args.compiler, '-std=c++20', '-fsyntax-only',
                    '-I' + str(ROOT / 'third_party/cps2recomp/runtime'),
                    *map(str, sorted(gen.glob('native_*.cpp')))], check=True)
    report = json.loads(result.stdout)
    report['generated_control_flow_compiles'] = True
    report['scope'] = 'CPU status transfers only; graphics and gameplay are not exercised'
    (ROOT / 'evidence/status_codegen_checks.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
