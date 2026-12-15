#!/usr/bin/env python3
"""Sample only hidden loading work and verify that sampling changes no guest result."""
import csv
import hashlib
import json
import os
from pathlib import Path
import subprocess
import time
from build_saturn_native import helpers

ROOT=Path(__file__).resolve().parents[1]
REF=Path('/tmp/alpha-saturn-reference');NATIVE=Path('/tmp/alpha-saturn-native')
OUT=Path('/tmp/alpha-saturn-loading-profile')
def main():
    OUT.mkdir(exist_ok=True)
    baseline=ROOT/'evidence/saturn_loading_first_transition.json'
    expected=json.loads(baseline.read_text())
    if expected['requested_cycles']!=1100000000 or not expected['ok']:raise SystemExit('A verified first-transition baseline is required')
    core=OUT/'native_profile_core.c';core.write_text(helpers())
    includes=[REF/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',
        ROOT/'third_party/SaturnRecomp/recompiler/include',ROOT/'third_party/SaturnRecomp/external/sh2-recomp-core/common',
        NATIVE/'generated',ROOT/'cache/validation-sdk/include']
    flags=['cc','-std=gnu11','-O2',*['-I'+str(p) for p in includes]]
    obj=OUT/'core.o'
    subprocess.run(flags+['-DALPHA_SATURN_LOADING_PROFILE','-c',str(core),'-o',str(obj)],check=True)
    objects=[obj,*[p for p in sorted((NATIVE/'objects').glob('*.o')) if p.name!='native_core.o'],
        *sorted(Path('/tmp/alpha-saturn-sound/objects').glob('*.o')),
        *[p for p in REF.glob('*.o') if p.name not in {'sh2_interp.o','sh2_decoder.o','m68k.o'}]]
    exe=OUT/'sample-loading'
    subprocess.run(flags+['-DALPHA_SATURN_DIAGNOSTICS',str(ROOT/'tests/saturn_host_play.c'),str(ROOT/'tools/saturn_loading_profile.c'),
        *[str(ROOT/'src/saturn'/name) for name in ['runtime.c','canvas.c','canvas_raster.c']],
        '/tmp/alpha-saturn-canvas/canvas_composite.o',*map(str,objects),'-Wl,--gc-sections',
        '-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-l:libsodium.so.23','-lm','-o',str(exe)],check=True)
    env=os.environ.copy();table=OUT/'loading.csv'
    env.update(ALPHA_SATURN_FAST_DATA='1',ALPHA_SATURN_HIDE_LOADING='1',ALPHA_SATURN_LOADING_PROFILE=str(table))
    for key in ['ALPHA_SATURN_VIEWPORT','ALPHA_SATURN_VIEWPORT_FEATURES','ALPHA_SATURN_NATIVE_CULLING','ALPHA_SATURN_CANVAS_MIRROR',
        'ALPHA_SATURN_CODE_TRACE','ALPHA_SATURN_CODE_WINDOWS','ALPHA_SATURN_SOUND_FETCH_TRACE']:
        env.pop(key,None)
    started=time.monotonic()
    result=subprocess.run([str(exe),str(ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd'),str(ROOT/'cache/saturn/bios.bin'),
        str(ROOT/'tests/saturn_zero3_two_player_inputs.txt'),'1100000000',str(OUT/'native')],env=env,capture_output=True,text=True)
    (ROOT/'evidence/saturn_loading_profile.log').write_text(result.stdout+result.stderr)
    actual=json.loads(result.stdout.strip().splitlines()[-1])
    keys=['ok','fields','cycles','main_pc','sound_pc','compiled_main','compiled_sound','state_sha256','audio_frames','audio_sha256','captures']
    differences=[k for k in keys if actual[k]!=expected[k]]
    if result.returncode or differences:raise SystemExit('Loading sampling changed guest results: '+str(differences))
    with table.open() as f:rows=[dict(core=int(r['core']),pc=int(r['pc'],16),scheduler_cycles=int(r['scheduler_cycles']),calls=int(r['calls'])) for r in csv.DictReader(f)]
    rows.sort(key=lambda r:r['scheduler_cycles'],reverse=True);total=sum(r['scheduler_cycles'] for r in rows)
    report=dict(passed=True,baseline=str(baseline.relative_to(ROOT)),guest_state_audio_and_instruction_counts_identical=True,
        binary_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),elapsed_seconds=time.monotonic()-started,
        shipping=False,metric='Scheduler slice time assigned at the sampled PC while the loading screen is active; approximate time distribution',
        total_scheduler_cycles=total,rows=rows)
    (ROOT/'evidence/saturn_loading_profile.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(dict(passed=True,total_scheduler_cycles=total,top=[dict(**r,percent=round(100*r['scheduler_cycles']/total,2)) for r in rows[:20]]),indent=2))
if __name__=='__main__':main()
