#!/usr/bin/env python3
"""Read-only original-code sound trace for the saved Saturn controller path."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import time

ROOT=Path(__file__).resolve().parents[1]
REF=Path('/tmp/alpha-saturn-reference')
OUT=Path('/tmp/alpha-saturn-sound')

def main():
    OUT.mkdir(exist_ok=True)
    includes=[REF/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',
              ROOT/'third_party/SaturnRecomp/recompiler/include']
    exe=OUT/'reference-sound-boundary'
    subprocess.run(['cc','-std=gnu11','-O2',*['-I'+str(p) for p in includes],
        str(ROOT/'tests/saturn_boot_boundary.c'),*map(str,REF.glob('*.o')),
        '-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),
        '-lm','-o',str(exe)],check=True)
    env=os.environ.copy()
    env['SATURN_PADSEQ']=','.join((ROOT/'tests/saturn_zero3_start_inputs.txt').read_text().splitlines())
    for name in ['SATURN_PADSEQ_FILE','ALPHA_SATURN_CODE_TRACE','ALPHA_SATURN_CODE_WINDOWS']:
        env.pop(name,None)
    env['ALPHA_SATURN_SOUND_TRACE']=str(OUT/'original.trace')
    env['ALPHA_SATURN_SOUND_IMAGES']=str(OUT/'reset-')
    env['ALPHA_SATURN_SOUND_BOUNDARY']='1'
    env['SATURN_WAV']=str(ROOT/'cache/oracle/saturn/zero3_sound_reference.wav')
    started=time.monotonic()
    with (ROOT/'evidence/saturn_sound_reference.log').open('w') as log:
        result=subprocess.run([str(exe),str(ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd'),
            str(ROOT/'cache/saturn/bios.bin'),'3000000000',str(OUT/'reference')],stdout=log,stderr=subprocess.STDOUT,env=env)
    report=dict(returncode=result.returncode,elapsed_seconds=time.monotonic()-started,
        binary_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),trace=str(OUT/'original.trace'),
        reset_images=[str(p) for p in sorted(OUT.glob('reset-*.bin'))],
        log='evidence/saturn_sound_reference.log',sound_execution='Original interpreter reference only',
        source_driver='evidence/saturn_sound_driver_input.json',static_sound_verified=False)
    (ROOT/'evidence/saturn_sound_trace.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
    if result.returncode:raise SystemExit('Original sound trace failed; inspect retained diagnostics')

if __name__=='__main__':main()
