#!/usr/bin/env python3
"""Link both strict static CPUs to the same bounded Saturn platform harness."""
import hashlib
import json
from pathlib import Path
import re
import subprocess

ROOT=Path(__file__).resolve().parents[1]
REF=Path('/tmp/alpha-saturn-reference')
MAIN=Path('/tmp/alpha-saturn-native')
SOUND=Path('/tmp/alpha-saturn-sound')

def main():
    flags=['cc','-std=gnu11','-O2',*['-I'+str(p) for p in [REF/'include',ROOT/'src/saturn',
        ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include']]]
    platform=[p for p in REF.glob('*.o') if p.name not in {'sh2_interp.o','sh2_decoder.o','m68k.o'}]
    objects=sorted((MAIN/'objects').glob('*.o'))+sorted((SOUND/'objects').glob('*.o'))+platform
    link=['-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-lm']
    native=MAIN/'native-boundary';harness=ROOT/'tests/saturn_boot_boundary.c'
    subprocess.run(flags+['-DALPHA_NATIVE_SH2','-DALPHA_NATIVE_SOUND',str(harness),*map(str,objects),
        '-Wl,--gc-sections',*link,'-o',str(native)],check=True)
    reference=MAIN/'reference-boundary'
    subprocess.run(flags+[str(harness),*map(str,REF.glob('*.o')),*link,'-o',str(reference)],check=True)
    symbols=subprocess.run(['nm',str(native)],capture_output=True,text=True,check=True).stdout
    forbidden=['sh2_decode','decode_cached','sh2_step_impl','exec_one','FAST_SIMPLE','step','alpha_sound_semantics','fetch16','fetch32']
    for name in forbidden:
        if re.search(r'\b'+name+r'\b',symbols):raise ValueError('Unspecialized CPU function linked: '+name)
    report=dict(native_binary=str(native),bytes=native.stat().st_size,sha256=hashlib.sha256(native.read_bytes()).hexdigest(),
        main_cpu='Fixed compiled SH-2 instructions',sound_cpu='Fixed compiled 68000 instructions',
        cpu_decoder_objects_excluded=['sh2_interp.o','sh2_decoder.o','m68k.o'],forbidden_symbols_absent=forbidden,
        bounded_platform_verification_pending=True,renderer_targets_verified=False,native_game_built=False)
    (ROOT/'evidence/saturn_all_static_build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
