#!/usr/bin/env python3
"""One-pass static ARM adapter for the two verified NAOMI sound programs.

Driver identity is selected at reset release, never decoded per instruction.
Only observed code locations are emitted. Unknown images/targets fail.
"""
import hashlib
import json
from pathlib import Path
import zipfile
from emit_naomi_arm import emit_specializations

ROOT=Path(__file__).resolve().parents[1]
RUNTIME=ROOT/'third_party/dream-recomp/runtime'

def generate(game_only=False):
    handoff=json.loads((ROOT/'evidence/naomi_aica_handoff.json').read_text())
    bios=None
    if not game_only:
        archive=ROOT/'cache/oracle/naomi/exact-audio/reference.zip'
        if hashlib.sha256(archive.read_bytes()).hexdigest()!=handoff['archive_sha256']:
            raise ValueError('Original BIOS sound reference differs')
        with zipfile.ZipFile(archive) as z:bios=z.read('bios-driver.bin')
    game=(ROOT/'cache/oracle/naomi/aica/reset_0_frame_704.arm.bin').read_bytes()
    game_record=json.loads((ROOT/'evidence/naomi_arm_game_aot.json').read_text())
    if hashlib.sha256(game).hexdigest()!=game_record['trace']['image_sha256']:
        raise ValueError('Original game sound image differs')
    if bios is not None and hashlib.sha256(bios).hexdigest()!=handoff['native']['image_sha256']:
        raise ValueError('Original BIOS sound image differs')
    programs=[];opcodes=[];identity=[]
    for name,data in ([('game',game)] if game_only else [('bios',bios),('game',game)]):
        rows=json.loads((ROOT/f'cache/aot/naomi_arm_{name}/trace.json').read_text())
        live=ROOT/f'cache/aot/naomi_arm_{name}/boot_trace.json'
        if live.exists():
            observed=json.loads(live.read_text())
            for pc,opcode in observed.items():
                if pc in rows and rows[pc]!=opcode:raise ValueError('Conflicting original ARM observations')
                rows[pc]=opcode
        if name=='game':
            rows={int(pc,0):int(op,0)for pc,op in rows.items()};anchors=len(rows);pending=list(rows);visited=set()
            while pending:
                pc=pending.pop()
                if pc in visited:continue
                if pc&3 or pc<0 or pc+4>len(data):raise ValueError('ARM direct branch leaves original sound image')
                visited.add(pc)
                if len(visited)>16384:raise ValueError('Unexpectedly large ARM control-flow closure')
                op=int.from_bytes(data[pc:pc+4],'little');rows[pc]=op;cond=op>>28;group=(op>>25)&7
                if cond==15:continue
                if group==5:
                    displacement=op&0xffffff
                    if displacement&0x800000:displacement-=0x1000000
                    pending.append(pc+8+4*displacement)
                    if cond!=14 or op&(1<<24):pending.append(pc+4)
                    continue
                indirect=(op&0x0ffffff0)==0x012fff10
                indirect|=group==4 and bool(op&(1<<20)) and bool(op&(1<<15))
                indirect|=((op>>26)&3)==1 and bool(op&(1<<20)) and ((op>>12)&15)==15
                indirect|=((op>>26)&3)==0 and ((op>>12)&15)==15 and ((op>>21)&15)not in (8,9,10,11)
                if not indirect or cond!=14:pending.append(pc+4)
            (ROOT/'cache/aot/naomi_arm_game/static-closure.json').write_text(json.dumps(dict(original_sha256=hashlib.sha256(data).hexdigest(),trace_anchors=anchors,compiled_locations=len(rows),runtime_decoder=False),indent=2)+'\n')
            rows={hex(pc):hex(op)for pc,op in sorted(rows.items())}
        cases=[]
        for key,value in rows.items():
            pc,opcode=int(key,0),int(value,0)
            if pc&3 or pc<0 or pc+4>len(data) or int.from_bytes(data[pc:pc+4],'little')!=opcode:
                raise ValueError('Observed ARM code differs from its original program')
            opcodes.append(opcode)
            cases.append(f'case 0x{pc:08x}u:a.execute_native<0x{opcode:08x}u>();return;')
        programs.append('static void '+name+'_driver(dream::aica::Arm7& a) {switch(a.next_pc()) {\n'+
            '\n'.join(cases)+'\ndefault:std::fprintf(stderr,"NAOMI_SOUND_MISSING pc=%08x\\n",a.next_pc());throw std::runtime_error("missing compiled '+name+' ARM target");}}\n')
        identity.append('constexpr std::array<std::uint8_t,64> '+name+'_identity={'+','.join(str(b) for b in data[:64])+'};\n')
    header='''#pragma once
#include <span>
#include "dream/runtime/aica/arm7.h"
namespace alpha::naomi {
dream::aica::Arm7::NativeExecutor select_sound_driver(std::span<const std::uint8_t> wave_ram);
}
'''
    source='''#include "sound_drivers.h"
#include "arm7_native_ops.h"
#include <algorithm>
#include <array>
#include <stdexcept>
#include <cstdio>
namespace dream::aica {
'''+emit_specializations(RUNTIME,opcodes)+'''
}
namespace alpha::naomi {
'''+''.join(programs)+''.join(identity)+'''
dream::aica::Arm7::NativeExecutor select_sound_driver(std::span<const std::uint8_t> wave_ram) {
    if(wave_ram.size()<64)throw std::runtime_error("short native sound program identity");
'''+('' if game_only else '    if(std::equal(bios_identity.begin(),bios_identity.end(),wave_ram.begin()))return &bios_driver;\n')+'''
    if(std::equal(game_identity.begin(),game_identity.end(),wave_ram.begin()))return &game_driver;
    throw std::runtime_error("unknown native sound program identity");
}
}
'''
    output=ROOT/('cache/aot/naomi_sound_native' if game_only else 'cache/aot/naomi_sound');output.mkdir(parents=True,exist_ok=True)
    for name,text in [('sound_drivers.h',header),('sound_drivers.cpp',source)]:
        path=output/name
        if not path.exists() or path.read_text()!=text:path.write_text(text)
    return output

if __name__=='__main__':print('Generated verified static sound adapter:',generate())
