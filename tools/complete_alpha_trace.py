#!/usr/bin/env python3
"""Resolve only actual strict-native Alpha traps offline, preserving each trace.

Completing a bounded trace proves coverage of that trace, not playable content
or correctness of the still-inventoried PS2 native service replacements.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[1]


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--assets',type=Path,default=Path('/tmp/alpha-runtime'))
    p.add_argument('--work',type=Path,default=Path('/tmp/alpha-native-board'))
    p.add_argument('--output',type=Path,default=Path('/tmp/alpha-board-trace'))
    p.add_argument('--frames',type=int,default=600)
    a=p.parse_args();a.work.mkdir(parents=True,exist_ok=True)
    recovered=ROOT/'cache/anthology/recovered_ro1'
    program=(a.assets/'program.bin').read_bytes()
    if program!=(recovered/'program.bin').read_bytes():
        raise ValueError('Runtime Alpha program is stale; regenerate the source asset profile')
    program_hash=hashlib.sha256(program).hexdigest()
    main_seed=recovered/'entries_complete.txt';sound_seed=recovered/'sound_entries.txt'
    main_entries={int(x,16) for x in main_seed.read_text().split()}
    sound_entries={int(x,16) for x in sound_seed.read_text().split()}
    known={int(x.split()[0],16) for x in (recovered/'carte_image.txt').read_text().splitlines()}
    hooks=recovered/'service_hooks.txt'
    build=[sys.executable,str(ROOT/'tools/build_board_check.py'),'--generated',str(ROOT/'cache/aot/alpha'),
           '--sound-generated',str(ROOT/'cache/aot/alpha_sound'),'--work',str(a.work),
           '--test-source',str(ROOT/'tests/alpha_board.cpp'),'--jobs','2']
    attempts=[];env=dict(os.environ,ALPHA_FRAMES=str(a.frames))
    report=ROOT/'evidence/alpha_native_trace.json'
    for attempt in range(100):
        logpath=a.work/f'run_{attempt:03d}.log'
        with logpath.open('w') as log:
            result=subprocess.run([str(a.work/'alpha_board'),str(a.assets),str(a.output)],
                                  stdout=log,stderr=subprocess.STDOUT,env=env)
        trace=logpath.read_text()
        row=dict(attempt=attempt,returncode=result.returncode,trace=logpath.name)
        attempts.append(row)
        record=dict(game='alpha',program_sha256=program_hash,requested_frames=a.frames,attempts=attempts,
                    completed=result.returncode==0,playable_acceptance=False,
                    scope='Bounded strict-native source-program bring-up only; native-service parity remains open')
        report.write_text(json.dumps(record,indent=2)+'\n')
        if result.returncode==0:
            (ROOT/'evidence/alpha_native_trace.log').write_text(trace)
            print(trace[-5000:]);return
        sound=re.search(r'STRICT_NATIVE_Z80_(?:EI_)?MISSING pc=([0-9A-F]+)',trace)
        main=re.search(r'STRICT_NATIVE_(?:GUEST_)?MISSING pc=([0-9A-F]+)',trace)
        if sound:
            pc=int(sound[1],16)
            if pc in sound_entries:raise ValueError('Repeated sound target; no progress')
            sound_entries.add(pc);sound_seed.write_text(''.join(f'{v:04x}\n' for v in sorted(sound_entries)))
            row.update(processor='z80',new_offline_target=f'{pc:04x}')
            command=[sys.executable,str(ROOT/'third_party/cps2recomp/tools/recompz80.py'),
                     '--program',str(a.assets/'sound_program.bin'),'--entries',str(sound_seed),
                     '--out',str(ROOT/'cache/aot/alpha_sound'),'--strict-native']
        elif main:
            pc=int(main[1],16)
            if pc in main_entries or pc not in known:
                raise ValueError(f'Unverified or repeated main target {pc:x}; inspect original instructions')
            main_entries.add(pc);main_seed.write_text(''.join(f'{v:06x}\n' for v in sorted(main_entries)))
            row.update(processor='68000',new_offline_target=f'{pc:06x}')
            command=[sys.executable,str(ROOT/'third_party/cps2recomp/tools/recomp.py'),
                     '--program',str(recovered/'program.bin'),'--entries',str(main_seed),
                     '--out',str(ROOT/'cache/aot/alpha'),'--no-tables','--hooks',str(hooks)]
        else:
            print(trace[-5000:]);raise ValueError('Different native fault; preserved for diagnosis')
        report.write_text(json.dumps(record,indent=2)+'\n')
        print('Offline target',row['processor'],row['new_offline_target'],flush=True)
        with (a.work/f'generation_{attempt:03d}.log').open('w') as log:
            subprocess.run(command,stdout=log,stderr=subprocess.STDOUT,check=True)
        with (a.work/f'build_{attempt:03d}.log').open('w') as log:
            subprocess.run(build,stdout=log,stderr=subprocess.STDOUT,check=True)
    raise ValueError('Coverage limit reached; no interpreter fallback allowed')


if __name__=='__main__':main()
