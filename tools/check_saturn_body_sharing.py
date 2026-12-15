#!/usr/bin/env python3
"""Verify shared native bodies against the independent original SH-2 core."""
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[1]
OUT=Path('/tmp/alpha-saturn-body-sharing-check')
REFERENCE=Path('/tmp/alpha-saturn-reference')


def main():
    OUT.mkdir(exist_ok=True)
    words=[0xe345,0x7331,0x312c,0x920a,0xd107,0xc708,0xa001,0xb001,
           0x8901,0x8b01,0x8d01,0x8f01,0x400b,0x402b,0x0023,0x0003,
           0x000b,0x002b,0x4e0e,0x2ab2,0x6ba2,0x0009]
    bases=[0x06004000,0x06014000,0x06024002]
    ir=OUT/'fixture.jsonl';generated=OUT/'generated'
    order=OUT/'entry_order.txt';pool=order.with_suffix('.bodies.json')
    # This small private fixture deliberately starts fresh; game caches do not.
    order.write_text('');pool.unlink(missing_ok=True)
    prior_chunks={}
    for count in (1,3):
        records=[(base+n*64+offset,word if offset==0 else 0x7004)
                 for base in bases[:count] for n,word in enumerate(words) for offset in (0,2)]
        records += [(0x06050000+2*n,0x0009) for n in range(256)]
        run=subprocess.run([str(REFERENCE/'trace-ir')],input=''.join(f'0 {pc:08x} {word:04x} 0\n' for pc,word in records),
                           capture_output=True,text=True,check=True)
        ir.write_text(run.stdout)
        command=[sys.executable,str(ROOT/'tools/emit_saturn_trace_aot.py'),'--ir',str(ir),
                 '--entry-order',str(order),'--output',str(generated)]
        if count==3:command+=['--pool-equivalent']
        subprocess.run(command,check=True,capture_output=True)
        if count==1:prior_chunks={p.name:p.read_bytes() for p in generated.glob('aot_*.c')}
    manifest=json.loads((generated/'manifest.json').read_text())
    if any(not (generated/name).read_bytes().startswith(data) for name,data in prior_chunks.items()):
        raise ValueError('An existing native body moved or changed when coverage was appended')
    if manifest['shared_body_entries']<80:raise ValueError('Relocated fixture did not exercise body sharing')
    mapping=json.loads(pool.read_text());ordered=[tuple(int(v,16) for v in line.split()) for line in order.read_text().splitlines()]
    owners={index:owner for index,owner in mapping['aliases']}
    indices={key:index for index,key in enumerate(ordered)}
    for n in (4,5):
        aligned=indices[(bases[0]+n*64,words[n])];misaligned=indices[(bases[2]+n*64,words[n])]
        if owners.get(misaligned,misaligned)==owners.get(aligned,aligned):raise ValueError('Longword alignment incorrectly pooled')
    # Re-emitting an unchanged pool must preserve every translation unit exactly.
    before={p.name:p.read_bytes() for p in generated.glob('*.c')}
    subprocess.run(command[:-1],check=True,capture_output=True)
    if before!={p.name:p.read_bytes() for p in generated.glob('*.c')}:raise ValueError('Persistent body map is not stable')
    includes=['-I'+str(p) for p in [generated,REFERENCE/'include',ROOT/'src/saturn',
        ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/external/sh2-recomp-core/common']]
    flags=['cc','-std=gnu11','-O2',*includes]
    generated_objects=[]
    for path in [*sorted(generated.glob('aot_*.c')),generated/'registry.c']:
        obj=path.with_suffix('.o');subprocess.run(flags+['-c',str(path),'-o',str(obj)],check=True);generated_objects.append(obj)
    # Build the current driver in this fixture directory without changing game objects.
    from build_saturn_native import helpers
    core=OUT/'native_core.c';core.write_text(helpers());core_obj=OUT/'native_core.o'
    subprocess.run(flags+['-c',str(core),'-o',str(core_obj)],check=True)
    platform=[p for p in REFERENCE.glob('*.o') if p.name not in {'sh2_interp.o','sh2_decoder.o'}]
    common=['-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-lm']
    outputs={};reports={}
    for mode in ('native','reference'):
        exe=OUT/mode
        objects=platform+generated_objects+[core_obj] if mode=='native' else list(REFERENCE.glob('*.o'))
        subprocess.run(flags+(['-DALPHA_NATIVE_SH2'] if mode=='native' else [])+
                       [str(ROOT/'tests/saturn_body_sharing.c'),*map(str,objects),*common,'-o',str(exe)],check=True)
        if mode=='native':
            symbols=subprocess.run(['nm',str(exe)],capture_output=True,text=True,check=True).stdout
            if re.search(r'\b(?:sh2_decode|sh2_match|sh2_step_impl|exec_one)\b',symbols):raise ValueError('CPU fallback linked')
        state=OUT/(mode+'.bin');run=subprocess.run([str(exe),str(state)],capture_output=True,text=True,check=True)
        outputs[mode]=state.read_bytes();reports[mode]=json.loads(run.stdout.splitlines()[-1])
    if outputs['native']!=outputs['reference']:
        at=next((i for i,(a,b) in enumerate(zip(outputs['native'],outputs['reference'])) if a!=b),min(map(len,outputs.values())))
        raise ValueError(f'Native/reference relocation state difference at {at:#x}')
    report=dict(passed=True,reports=reports,identical_bytes=len(outputs['native']),
                boundary_sha256=hashlib.sha256(outputs['native']).hexdigest(),
                registry_entries=manifest['pc_opcode_versions'],native_bodies=manifest['native_bodies'],
                shared_body_entries=manifest['shared_body_entries'],persistent_map_stable=True,prior_bodies_preserved=True,
                unregistered_pc_stops=True,native_sh2_decoder_absent=True,
                scope='Distinct physical PCs, longword alignment, cached/cache-through aliases, literals, delay branches, JSR/RTE, memory and SR changes')
    (ROOT/'evidence/saturn_body_sharing_check.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
