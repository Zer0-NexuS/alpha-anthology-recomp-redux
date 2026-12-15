#!/usr/bin/env python3
"""Build a developer-only static-native paused-match trial console on Linux."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[1]
REF=Path('/tmp/alpha-saturn-reference')
OUT=Path('/tmp/alpha-saturn-lab')

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--cycles',type=int,default=4400000000)
    p.add_argument('--build-only',action='store_true')
    p.add_argument('--reference',action='store_true',help='Separate original-interpreter oracle, never shipped')
    p.add_argument('--trace-prefix',type=Path,help='Actual original fetch records; requires --reference and sequential steps')
    a=p.parse_args()
    if not 1<=a.cycles<=10000000000:p.error('Bounded boot cycle count required')
    if a.trace_prefix and not a.reference:p.error('Trace original fetches with the separate reference oracle')
    OUT.mkdir(exist_ok=True)
    subprocess.run(['python3',str(ROOT/'tools/build_saturn_compositor.py')],check=True,capture_output=True)
    objects=list(REF.glob('*.o')) if a.reference else [*sorted(Path('/tmp/alpha-saturn-native/objects').glob('*.o')),
        *sorted(Path('/tmp/alpha-saturn-sound/objects').glob('*.o')),
        *[path for path in REF.glob('*.o') if path.name not in {'sh2_interp.o','sh2_decoder.o','m68k.o'}]]
    exe=OUT/('reference-lab' if a.reference else 'native-lab')
    command=['cc','-std=gnu11','-O2','-Wall','-Wextra','-Werror','-DALPHA_SATURN_DIAGNOSTICS',
        *['-I'+str(path) for path in [REF/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',
        ROOT/'third_party/SaturnRecomp/recompiler/include',ROOT/'cache/validation-sdk/include']],
        str(ROOT/'tools/saturn_native_lab.c'),*[str(ROOT/'src/saturn'/name) for name in ['runtime.c','canvas.c','canvas_raster.c']],
        '/tmp/alpha-saturn-canvas/canvas_composite.o',*map(str,objects),'-Wl,--gc-sections',
        '-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-l:libsodium.so.23','-lm','-o',str(exe)]
    if a.reference:command.insert(1,'-DALPHA_SATURN_REFERENCE_CPU')
    subprocess.run(command,check=True)
    symbols=subprocess.check_output(['nm',str(exe)],text=True).split()
    if not a.reference and any(name in symbols for name in ['sh2_decode','sh2_step_impl','step','alpha_sound_semantics']):
        raise SystemExit('Generic CPU code linked into native diagnostics')
    report=dict(binary_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),generic_cpu_executor_linked=a.reference,
        purpose=('Separate original-interpreter oracle with independent per-child actual-fetch records' if a.reference else 'Linux development only; one native boot, copy-on-write child input trials; fresh independent CHD reader in each child'),
        player_facing=False,resumable_state_file=False)
    (ROOT/('evidence/saturn_reference_lab_build.json' if a.reference else 'evidence/saturn_native_lab_build.json')).write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report),flush=True)
    if not a.build_only:
        env=os.environ.copy()
        for key in ['ALPHA_SATURN_CODE_TRACE','ALPHA_SATURN_CODE_WINDOWS','ALPHA_SATURN_SOUND_FETCH_TRACE']:
            env.pop(key,None)
        if a.trace_prefix:
            prefix=str(a.trace_prefix.resolve())
            env.update(ALPHA_SATURN_CODE_TRACE=prefix+'.code.trace',ALPHA_SATURN_CODE_WINDOWS=prefix+'.windows.bin',
                ALPHA_SATURN_SOUND_FETCH_TRACE=prefix+'.sound.trace')
        raise SystemExit(subprocess.call([str(exe),str(ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd'),
            str(ROOT/'cache/saturn/bios.bin'),str(ROOT/'tests/saturn_zero3_two_player_inputs.txt'),str(a.cycles)],env=env))

if __name__=='__main__':main()
