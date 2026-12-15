#!/usr/bin/env python3
"""Compile observed Gem Fighter branch targets offline, retaining strict traps."""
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
    p.add_argument('--assets',type=Path,default=Path('/tmp/gemfighter-runtime'))
    p.add_argument('--work',type=Path,default=Path('/tmp/gemfighter-native-board'))
    p.add_argument('--output',type=Path,default=Path('/tmp/gemfighter-trace'))
    p.add_argument('--frames',type=int,default=600);p.add_argument('--inputs',type=Path)
    p.add_argument('--compare',action='store_true');p.add_argument('--restore',action='store_true')
    a=p.parse_args();a.work.mkdir(parents=True,exist_ok=True)
    recovered=ROOT/'cache/anthology/recovered_ro7';program=(a.assets/'program.bin').read_bytes()
    if program!=(recovered/'program.bin').read_bytes():raise ValueError('Gem Fighter runtime is stale')
    seeds={kind:recovered/name for kind,name in [('68000','entries_complete.txt'),('z80','sound_entries.txt')]}
    entries={kind:{int(x,16) for x in path.read_text().split()} for kind,path in seeds.items()}
    known={int(x.split()[0],16) for x in (recovered/'carte_image.txt').read_text().splitlines()}
    build=[sys.executable,str(ROOT/'tools/build_board_check.py'),'--generated',str(ROOT/'cache/aot/gemfighter'),
        '--sound-generated',str(ROOT/'cache/aot/gemfighter_sound'),'--work',str(a.work),
        '--test-source',str(ROOT/'tests/anthology_board.cpp'),'--jobs','4']
    env=dict(os.environ,ANTHOLOGY_GEMFIGHTER='1',ANTHOLOGY_FRAMES=str(a.frames))
    if a.inputs:env['ANTHOLOGY_INPUTS']=str(a.inputs.resolve())
    if a.compare:env['ANTHOLOGY_COMPARE_REFERENCE']='1'
    if a.restore:env['ANTHOLOGY_RESTORE_CHECK']='1'
    attempts=[];report=ROOT/'evidence/gemfighter_native_trace.json'
    def save(completed=False):
        report.write_text(json.dumps(dict(game='gemfighter',program_sha256=hashlib.sha256(program).hexdigest(),
            requested_frames=a.frames,attempts=attempts,completed=completed,playable_acceptance=False,
            compare_diagnostic_blocks=a.compare,cold_restore_check=a.restore,
            scope='Bounded native coverage only; original services/content and Windows acceptance remain open'),indent=2)+'\n')
    for attempt in range(100):
        logpath=a.work/f'gem_run_{attempt:03d}.log'
        with logpath.open('w') as log:
            result=subprocess.run([str(a.work/'anthology_board'),str(a.assets),str(a.output)],
                stdout=log,stderr=subprocess.STDOUT,env=env)
        trace=logpath.read_text();row=dict(attempt=attempt,returncode=result.returncode,trace=logpath.name)
        attempts.append(row);save(result.returncode==0)
        if result.returncode==0:
            (ROOT/'evidence/gemfighter_native_trace.log').write_text(trace);print(trace[-4500:]);return
        sound=re.search(r'STRICT_NATIVE_Z80_(?:EI_)?MISSING pc=([0-9A-F]+)',trace)
        main=re.search(r'STRICT_NATIVE_(?:GUEST_)?MISSING pc=([0-9A-F]+)',trace)
        if sound:kind='z80';pc=int(sound[1],16)
        elif main:kind='68000';pc=int(main[1],16)
        else:print(trace[-5000:]);raise ValueError('Different Gem Fighter fault; preserved for diagnosis')
        if pc in entries[kind] or kind=='68000' and pc not in known:
            raise ValueError(f'Unverified/repeated {kind} target {pc:x}')
        if kind=='z80' and pc>=0x8000:raise ValueError('Banked sound target needs a separate mapping audit')
        entries[kind].add(pc);seeds[kind].write_text(''.join(f'{x:06x}\n' for x in sorted(entries[kind])))
        row.update(processor=kind,new_offline_target=f'{pc:06x}');save()
        tool='recompz80.py' if kind=='z80' else 'recomp.py'
        command=[sys.executable,str(ROOT/'third_party/cps2recomp/tools'/tool),'--program',
            str(a.assets/'sound_program.bin' if kind=='z80' else recovered/'program.bin'),
            '--entries',str(seeds[kind]),'--out',str(ROOT/'cache/aot'/('gemfighter_sound' if kind=='z80' else 'gemfighter'))]
        command+=['--strict-native'] if kind=='z80' else ['--no-tables','--hooks',str(recovered/'service_hooks.txt')]
        print('Offline target',kind,hex(pc),flush=True)
        for label,cmd in [('generation',command),('build',build)]:
            with (a.work/f'gem_{label}_{attempt:03d}.log').open('w') as log:
                subprocess.run(cmd,stdout=log,stderr=subprocess.STDOUT,check=True)
    raise ValueError('Native coverage limit reached; interpreter fallback is prohibited')


if __name__=='__main__':main()
