#!/usr/bin/env python3
"""Complete sound AOT entries for a bounded native gameplay scenario.

Only PCs actually trapped during the selected trace become offline seeds.
This is scenario coverage, not a claim about every possible game sound.
"""
import argparse
from pathlib import Path
import re
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--scenario',choices=['board','training','audio','audio-all'],default='board')
p.add_argument('--work-root',type=Path,default=Path('/tmp/alpha-anthology'))
p.add_argument('--sdl-library',type=Path)
p.add_argument('--sodium-library',type=Path)
a=p.parse_args();work=a.work_root
main=work/'ro3-aot-complete';sound=work/'ro3-z80-aot';objects=work/'ro3-execution-complete'
if not main.is_dir():main=ROOT/'cache/aot/ro3'
if a.scenario!='board' and not all([a.sdl_library,a.sodium_library]):p.error('Frontend traces need native SDL3 and libsodium libraries')
seed=ROOT/'cache/anthology/recovered_ro3/sound_entries.txt'
entries=set(seed.read_text(encoding='utf-8').split()) if seed.exists() else set()
entries.add('0eca')
build=[sys.executable,str(ROOT/'tools/build_board_check.py'),'--generated',str(main),'--sound-generated',str(sound)]
if objects.is_dir():build+=['--cpu-objects',str(objects)]
if a.scenario!='board':
    source='ro3_training' if a.scenario=='training' else 'ro3_audio'
    build+=['--app','--test-source',str(ROOT/('tests/'+source+'.cpp')),'--vendor',str(ROOT/'third_party/RecompHostKit/vendor/windows'),
            '--sdl-library',str(a.sdl_library),'--sodium-library',str(a.sodium_library),'--work',str(work/'ro3-app-dev')]
    if a.scenario=='training':
        runner=[str(work/'ro3-app-dev/ro3_training'),str(work/'ro3-runtime'),str(ROOT/'tests/ro3_training_inputs.txt'),str(work/'training_proof.ppm')]
        logpath=ROOT/'evidence/training_proof.log'
    else:
        runner=[str(work/'ro3-app-dev/ro3_audio'),str(work/'ro3-runtime')]
        logpath=ROOT/'evidence/audio_preview_check.log'
        if a.scenario=='audio-all':runner+=['--all-sounds'];logpath=ROOT/'evidence/audio_all_check.log'
else:
    build+=['--work',str(work/'ro3-board-check')]
    runner=[str(work/'ro3-board-check/ro3_board_check'),str(ROOT/'cache/anthology/recovered_ro3/program.bin'),
            str(ROOT/'cache/anthology/recovered_ro3/ext_a04000.bin'),str(work/'ro3-runtime'),str(work/'ro3-board-output')]
    logpath=ROOT/'evidence/ro3_board_trace.log'
for attempt in range(100):
    seed.write_text('\n'.join(sorted(entries))+'\n',encoding='utf-8')
    subprocess.run([sys.executable,str(ROOT/'third_party/cps2recomp/tools/recompz80.py'),'--program',str(work/'ro3-runtime/sound_program.bin'),
                    '--entries',str(seed),'--out',str(sound),'--strict-native'],check=True)
    subprocess.run(build,check=True)
    with logpath.open('w',encoding='utf-8') as log:r=subprocess.run(runner,stdout=log,stderr=subprocess.STDOUT)
    trace=logpath.read_text(encoding='utf-8')
    if r.returncode==0:
        print('Strict native '+a.scenario+' trace completed.',flush=True);break
    found=re.search(r'STRICT_NATIVE_Z80_(?:EI_)?MISSING pc=([0-9A-F]+)',trace)
    if not found or found[1].lower() in entries:
        print(trace[-3000:],flush=True);raise SystemExit('Different fault; inspect the preserved trace.')
    entries.add(found[1].lower());print('Offline sound target:',found[1],flush=True)
else:raise SystemExit('Sound trace coverage limit reached')
