#!/usr/bin/env python3
"""Verify the measured idle optimization with folding disabled/enabled."""
import hashlib
import json
from pathlib import Path
import subprocess
ROOT=Path(__file__).resolve().parents[1];REF=Path('/tmp/alpha-saturn-reference');OUT=Path('/tmp/alpha-saturn-native')
def main():
    objects=[*sorted((OUT/'objects').glob('*.o')),*sorted(Path('/tmp/alpha-saturn-sound/objects').glob('*.o')),
        *[p for p in REF.glob('*.o') if p.name not in {'sh2_interp.o','sh2_decoder.o','m68k.o'}]]
    exe=OUT/'idle-wait-check'
    command=['cc','-std=gnu11','-O2','-Wall','-Wextra','-Werror',
        *['-I'+str(p) for p in [REF/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include']],
        str(ROOT/'tests/saturn_idle_wait.c'),*map(str,objects),'-Wl,--gc-sections',
        '-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-lm','-o',str(exe)]
    subprocess.run(command,check=True)
    result=subprocess.run([str(exe),str(ROOT/'cache/saturn/zero3/1STREAD.PRG')],capture_output=True,text=True)
    (ROOT/'evidence/saturn_idle_wait.log').write_text(result.stdout+result.stderr)
    if result.returncode:raise SystemExit(result.stdout+result.stderr)
    report=json.loads(result.stdout.strip().splitlines()[-1]);report['binary_sha256']=hashlib.sha256(exe.read_bytes()).hexdigest()
    report['full_game_acceptance']=False
    (ROOT/'evidence/saturn_idle_wait.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
