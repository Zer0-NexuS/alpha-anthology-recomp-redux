#!/usr/bin/env python3
"""Compare original native drawing commands before/after semantic meter offsets."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
ROOT=Path(__file__).resolve().parents[1]
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('fixture',type=Path,nargs='?',default=ROOT/'cache/saturn/zero3/render_fixtures/meter_layout.render.bin');a=p.parse_args()
    ref=Path('/tmp/alpha-saturn-reference');main=Path('/tmp/alpha-saturn-native');sound=Path('/tmp/alpha-saturn-sound')
    objects=[*sorted((main/'objects').glob('*.o')),*sorted((sound/'objects').glob('*.o')),
        *[p for p in ref.glob('*.o') if p.name not in {'sh2_interp.o','sh2_decoder.o','m68k.o'}]]
    exe=main/'meter-layout-check'
    build=subprocess.run(['cc','-std=gnu11','-O2','-Wall','-Wextra','-Werror',*['-I'+str(p) for p in [ref/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include']],str(ROOT/'tests/saturn_meter_layout.c'),*map(str,objects),'-Wl,--gc-sections',
        '-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-lm','-o',str(exe)],capture_output=True,text=True)
    if build.returncode:raise SystemExit(build.stdout+build.stderr)
    symbols=subprocess.check_output(['nm',str(exe)],text=True).split()
    if any(name in symbols for name in ['sh2_decode','sh2_step_impl','step','alpha_sound_semantics']):raise SystemExit('Generic CPU executor linked into native meter check')
    run=subprocess.run([str(exe),str(a.fixture)],capture_output=True,text=True)
    (ROOT/'evidence/saturn_meter_layout.log').write_text(run.stdout+run.stderr)
    if run.returncode:raise SystemExit(run.stdout+run.stderr)
    report=json.loads(run.stdout.strip().splitlines()[-1]);report.update(binary_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),
        fixture_sha256=hashlib.sha256(a.fixture.read_bytes()).hexdigest(),interpreter_linked=False,retail_visual_verification_pending=True,
        scope='Isolated original drawing routine using render-fixture code/data; no full-game snapshot resume')
    (ROOT/'evidence/saturn_meter_layout.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
