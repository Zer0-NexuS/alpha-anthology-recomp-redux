#!/usr/bin/env python3
"""Compare separate native/reference SH-2 executables on synthetic cache/IRQ paths."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[1]
OUT=Path('/tmp/alpha-saturn-native-core-check')
REFERENCE=Path('/tmp/alpha-saturn-reference')


def main():
    OUT.mkdir(exist_ok=True)
    words=[0xe001,0xe1ff,0x301c,0x7001,0x4010,0x8901,0xe205,0x0009,0xe303,
           0xa002,0x7301,0xe300,0x0009,0x000b,0x0009]
    records=[(0x06004000+2*i,word) for i,word in enumerate(words)]
    records += [(0x06004000,0xe007),(0x06004100,0x0009),(0x06004102,0x002b),(0x06004104,0x0009)]
    records += [(0x06024002,0xe009)]
    run=subprocess.run([str(REFERENCE/'trace-ir')],input=''.join(f'0 {pc:08x} {word:04x} 0\n' for pc,word in records),
                       capture_output=True,text=True,check=True)
    ir=OUT/'fixture.jsonl';ir.write_text(run.stdout)
    generated=OUT/'generated'
    subprocess.run([sys.executable,str(ROOT/'tools/emit_saturn_trace_aot.py'),'--ir',str(ir),'--output',str(generated)],check=True)
    includes=['-I'+str(p) for p in [generated,REFERENCE/'include',ROOT/'src/saturn',
        ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/external/sh2-recomp-core/common']]
    flags=['cc','-std=gnu11','-O2',*includes]
    subprocess.run(flags+['-c',str(ROOT/'src/saturn/native_word_format.c'),
                          '-o',str(REFERENCE/'native_word_format.o')],check=True)
    generated_objects=[]
    for p in [*generated.glob('aot_*.c'),generated/'registry.c']:
        obj=p.with_suffix('.o');subprocess.run(flags+['-c',str(p),'-o',str(obj)],check=True);generated_objects.append(obj)
    platform=[p for p in REFERENCE.glob('*.o') if p.name not in {'sh2_interp.o','sh2_decoder.o'}]
    common=['-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-lm']
    test=ROOT/'tests/saturn_native_core.c'
    outputs={};reports={}
    for mode in ['native','reference']:
        exe=OUT/mode
        objects=platform+generated_objects+[Path('/tmp/alpha-saturn-native/objects/native_core.o')] if mode=='native' else list(REFERENCE.glob('*.o'))
        subprocess.run(flags+(['-DALPHA_NATIVE_SH2'] if mode=='native' else [])+[str(test),*map(str,objects),*common,'-o',str(exe)],check=True)
        if mode=='native':
            symbols=subprocess.run(['nm',str(exe)],capture_output=True,text=True,check=True).stdout
            for name in ('sh2_decode','sh2_match','sh2_step_impl','exec_one'):
                if any(line.split()[-1]==name for line in symbols.splitlines() if line.split()):raise ValueError(name+' unexpectedly linked')
        state=OUT/(mode+'.bin');run=subprocess.run([str(exe),str(state)],capture_output=True,text=True)
        if run.returncode:raise RuntimeError(mode+': '+run.stdout+run.stderr)
        outputs[mode]=state.read_bytes();reports[mode]=json.loads(run.stdout.splitlines()[-1])
    if outputs['native']!=outputs['reference']:
        at=next(i for i,(a,b) in enumerate(zip(outputs['native'],outputs['reference'])) if a!=b)
        raise ValueError(f'Native/reference architectural/cache/RAM difference at {at:#x}')
    report=dict(passed=True,reports=reports,identical_bytes=len(outputs['native']),
        boundary_sha256=hashlib.sha256(outputs['native']).hexdigest(),native_sh2_decoder_absent=True,
        scope='Separate executables: aliases, private cache, alternate compiled code, IRQ/NMI, branch slots and strict missing-version stop',
        retail_gameplay_verified=False,sound_aot_verified=False)
    (ROOT/'evidence/saturn_native_core_check.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))


if __name__=='__main__':main()
