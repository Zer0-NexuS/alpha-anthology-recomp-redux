#!/usr/bin/env python3
"""Verify native health layout with original UI code, packets and pixel data."""
import hashlib
import json
from pathlib import Path
import re
import subprocess

ROOT=Path(__file__).resolve().parents[1]


def main():
    ref=Path('/tmp/alpha-saturn-reference');exe=Path('/tmp/alpha-saturn-native/health-layout-check')
    subprocess.run(['python3',str(ROOT/'tools/build_saturn_compositor.py')],check=True,capture_output=True)
    objects=[*sorted(Path('/tmp/alpha-saturn-native/objects').glob('*.o')),
             *sorted(Path('/tmp/alpha-saturn-sound/objects').glob('*.o')),
             *[p for p in ref.glob('*.o') if p.name not in {'sh2_interp.o','sh2_decoder.o','m68k.o'}]]
    command=['cc','-std=gnu11','-O2','-Wall','-Wextra','-Werror',
             *['-I'+str(p) for p in [ref/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',
                                    ROOT/'third_party/SaturnRecomp/recompiler/include']],
             str(ROOT/'tests/saturn_health_layout.c'),str(ROOT/'src/saturn/canvas.c'),str(ROOT/'src/saturn/canvas_raster.c'),
             '/tmp/alpha-saturn-canvas/canvas_composite.o',*map(str,objects),'-Wl,--gc-sections',
             '-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-lm','-o',str(exe)]
    subprocess.run(command,check=True)
    symbols=subprocess.check_output(['nm',str(exe)],text=True)
    if re.search(r'\b(?:sh2_decode|sh2_step_impl|step|alpha_sound_semantics)\b',symbols):raise ValueError('Generic CPU executor linked')
    fixture=ROOT/'cache/saturn/zero3/render_fixtures/meter_layout.render.bin'
    run=subprocess.run([str(exe),str(fixture)],capture_output=True,text=True)
    (ROOT/'evidence/saturn_health_layout.log').write_text(run.stdout+run.stderr)
    if run.returncode:raise SystemExit(run.stdout+run.stderr)
    report=json.loads(run.stdout.strip().splitlines()[-1]);report.update(native_binary_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),
        fixture_sha256=hashlib.sha256(fixture.read_bytes()).hexdigest(),generic_cpu_executor=False,
        scope='Isolated original UI construction and original/native graphics; no captured-machine resume',
        live_native_capture_pending=True,windows_runtime_verified=False)
    (ROOT/'evidence/saturn_health_layout.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
