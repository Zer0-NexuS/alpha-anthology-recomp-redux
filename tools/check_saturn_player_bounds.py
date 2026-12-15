#!/usr/bin/env python3
"""Check the actual compiled Saturn clamp block and native guard failures."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
ROOT=Path(__file__).resolve().parents[1]
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('high_ram',type=Path,nargs='?',default=ROOT/'cache/saturn/zero3/render_fixtures/player_bounds.high.bin');a=p.parse_args()
    if a.high_ram.stat().st_size!=1048576:raise SystemExit('Exact original high-RAM diagnostic required')
    ref=Path('/tmp/alpha-saturn-reference');main=Path('/tmp/alpha-saturn-native');sound=Path('/tmp/alpha-saturn-sound')
    objects=[*sorted((main/'objects').glob('*.o')),*sorted((sound/'objects').glob('*.o')),
        *[p for p in ref.glob('*.o') if p.name not in {'sh2_interp.o','sh2_decoder.o','m68k.o'}]]
    exe=main/'player-bounds-check'
    subprocess.run(['cc','-std=gnu11','-O2','-Wall','-Wextra','-Werror',*['-I'+str(p) for p in [ref/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include']],str(ROOT/'tests/saturn_player_bounds.c'),*map(str,objects),'-Wl,--gc-sections',
        '-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-lm','-o',str(exe)],check=True)
    symbols=subprocess.check_output(['nm',str(exe)],text=True).split()
    if any(name in symbols for name in ['sh2_decode','sh2_step_impl','step','alpha_sound_semantics']):raise SystemExit('Generic CPU executor linked into native player-bound check')
    run=subprocess.run([str(exe),str(a.high_ram)],capture_output=True,text=True)
    (ROOT/'evidence/saturn_player_bounds.log').write_text(run.stdout+run.stderr)
    if run.returncode:raise SystemExit(run.stdout+run.stderr)
    report=json.loads(run.stdout.strip().splitlines()[-1]);report.update(binary_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),
        input_ram_sha256=hashlib.sha256(a.high_ram.read_bytes()).hexdigest(),interpreter_linked=False,retail_extended_gameplay_verified=False)
    (ROOT/'evidence/saturn_player_bounds.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
