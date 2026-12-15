#!/usr/bin/env python3
"""Compare original-paced and native-fast data transfers from the real disc."""
import hashlib
import json
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[1]
REF=Path('/tmp/alpha-saturn-reference')
OUT=Path('/tmp/alpha-saturn-native')

def main():
    subprocess.run(['python3',str(ROOT/'tools/build_saturn_compositor.py')],check=True,capture_output=True)
    objects=[*sorted((OUT/'objects').glob('*.o')),*sorted(Path('/tmp/alpha-saturn-sound/objects').glob('*.o')),
        *[p for p in REF.glob('*.o') if p.name not in {'sh2_interp.o','sh2_decoder.o','m68k.o'}]]
    exe=OUT/'loading-check'
    command=['cc','-std=gnu11','-O2','-Wall','-Wextra','-Werror','-DALPHA_SATURN_DIAGNOSTICS',
        *['-I'+str(p) for p in [REF/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include']],
        str(ROOT/'tests/saturn_loading.c'),*[str(ROOT/'src/saturn'/p) for p in ['runtime.c','canvas.c','canvas_raster.c']],
        '/tmp/alpha-saturn-canvas/canvas_composite.o',*map(str,objects),'-Wl,--gc-sections',
        '-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-lm','-o',str(exe)]
    subprocess.run(command,check=True)
    result=subprocess.run([str(exe),str(ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd'),str(ROOT/'cache/saturn/bios.bin'),
        str(ROOT/'cache/saturn/zero3/1STREAD.PRG')],capture_output=True,text=True)
    (ROOT/'evidence/saturn_loading.log').write_text(result.stdout+result.stderr)
    if result.returncode:raise SystemExit(result.stdout+result.stderr)
    report=json.loads(result.stdout.strip().splitlines()[-1])
    report.update(binary_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),
        startup_and_transition_acceptance=False,enabled_by_default=True)
    (ROOT/'evidence/saturn_loading.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
