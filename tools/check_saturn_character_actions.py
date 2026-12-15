#!/usr/bin/env python3
"""Check new real controller sequences after offline character-code expansion."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess

ROOT=Path(__file__).resolve().parents[1]
REPORT=ROOT/'evidence/saturn_character_actions.json'
OUT=Path('/tmp/alpha-saturn-roster')


def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()


def prepare():
    roster=json.loads((ROOT/'evidence/saturn_roster_reference.json').read_text())
    target=ROOT/'tests/saturn_character_actions';target.mkdir(exist_ok=True)
    cases=[]
    for index in (13,21,25,30):
        character=roster['cases'][index];lines=(ROOT/character['sequence']).read_text().splitlines()
        rows=[]
        for line in lines:
            parts=line.split();rows.append(tuple([int(parts[0]),int(parts[1],16),int(parts[2],16)]))
            if parts[0]=='900':break
        # Mirror directional motions for the two players. These are input
        # sequences, not a claim that every attempted special move activated.
        for direction in (0x80,0x40):
            other=0x40 if direction==0x80 else 0x80
            for button in (0x4000,0x2000,0x1000,4,1,2):
                rows.extend([(3,0x20,0x20),(3,0x20|direction,0x20|other),
                             (4,direction|button,other|button),(25,0,0)])
        for button in (0x4000,0x2000,0x1000):
            rows.extend([(3,0x80,0x40),(3,0x20,0x20),(3,0xa0,0x60),
                         (4,button|0xa0,button|0x60),(24,0,0)])
        rows.extend([(120,0x60,0xa0),(4,0x92,0x52),(48,0,0),
                     (24,0x90,0x50),(4,0x24,0x24),(48,0,0),(45,0x80,0x40),
                     (12,0x41,0x81),(45,0,0)])
        for p1,p2 in [(0x80,0x40),(0xa0,0x60),(0x20,0x20),(0x60,0xa0),
                      (0x40,0x80),(0x50,0x90),(0x10,0x10),(0x90,0x50)]:
            rows.append((2,p1,p2))
        rows.extend([(4,0x1000,0x1000),(60,0,0)])
        if len(rows)>256 or sum(r[0] for r in rows)>10800:raise ValueError('Unbounded input sequence')
        sequence=target/(character['name'].lower()+'.seq')
        sequence.write_text(''.join(f'{frames} {p1:04x} {p2:04x}\n' for frames,p1,p2 in rows))
        cases.append(dict(name=character['name'],sequence=str(sequence.relative_to(ROOT)),
                          reference_prefix=str(OUT/('actions-ref-'+character['name'].lower())),
                          native_prefix=str(OUT/('actions-native-'+character['name'].lower()))))
    report=dict(passed=False,cases=cases,synthetic_state_pokes=False,
                scope='Four selected characters: mirrored motion/charge/airborne/close-attack inputs; not full move-list acceptance')
    REPORT.write_text(json.dumps(report,indent=2)+'\n')
    for case in cases:print(f"probe {ROOT/case['sequence']} {case['reference_prefix']}")


def record(log,mode):
    data=json.loads(REPORT.read_text());output=log.read_text()
    matches=list(re.finditer(r'AUDIO (\{[^\n]+\})\s+RESULT ok=(\d+) prefix=([^\n]+)\s+CHILD exit=(\d+)\s+PARENT (\{[^\n]+\})',output))
    if len(matches)!=len(data['cases']):raise ValueError('Incomplete character action results')
    for case,match in zip(data['cases'],matches):
        prefix=case[mode+'_prefix'];audio=json.loads(match[1]);parent=json.loads(match[5])
        if (match[2]!='1' or match[4]!='0' or match[3]!=prefix or
                parent['high_sha256']!='23dc88f5c551556e2f79d15a5fde362f7da140b2995d3091035af562ef470f7c'):
            raise ValueError('Character action stopped or changed its parent; retain diagnostics')
        status=json.loads(Path(prefix+'.status.json').read_text())
        if not status['capture_ok'] or status['halted'] or status['viewport']['fault']:raise ValueError('Invalid action result')
        row=dict(status={k:status[k] for k in ('state_sha256','fields','cycles','main_pc','viewport')},
                 audio_frames=audio['frames'],audio_sha256=audio['sha256'],
                 image_sha256=sha(Path(prefix+'.png')),source_image_sha256=sha(Path(prefix+'.source.png')),
                 sequence_sha256=sha(ROOT/case['sequence']))
        case[mode]=row
        if mode=='native':
            different=[key for key in row if row[key]!=case['reference'][key]]
            case['different_fields']=different;case['passed']=not different
        print(json.dumps(dict(name=case['name'],mode=mode,passed=case.get('passed'))),flush=True)
    if mode=='reference':
        order=[tuple(int(value,16) for value in line.split()) for line in (ROOT/'cache/saturn/zero3/observed_ir_entry_order.txt').read_text().splitlines()]
        before=set(order[:172623]);expanded=set(order);observed=set()
        for case in data['cases']:
            path=Path(case['reference_prefix']+'.code.trace')
            for line in path.open():
                parts=line.split();observed.add((int(parts[1],16)&0x07ffffff,int(parts[2],16)))
        data['new_executed_versions_since_expansion']=len(observed-before)
        data['executed_versions_outside_expanded_registry']=[f'{pc:08x}/{word:04x}' for pc,word in sorted(observed-expanded)]
    else:
        data['passed']=all(case['passed'] for case in data['cases'])
        data['native_binary_sha256']=sha(Path('/tmp/alpha-saturn-lab/native-lab'))
    REPORT.write_text(json.dumps(data,indent=2)+'\n')
    if mode=='native' and not data['passed']:raise ValueError('Native action replay differs from original core')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('operation',choices=('prepare','record-reference','run-native','record-native','native'))
    parser.add_argument('--log',type=Path)
    args=parser.parse_args()
    if args.operation=='prepare':prepare();return
    if args.operation in ('record-reference','record-native'):
        if not args.log:parser.error('Supply the complete original lab output')
        record(args.log,'reference' if args.operation=='record-reference' else 'native');return
    data=json.loads(REPORT.read_text());env=os.environ.copy()
    for key in ('ALPHA_SATURN_CODE_TRACE','ALPHA_SATURN_CODE_WINDOWS','ALPHA_SATURN_SOUND_FETCH_TRACE','ALPHA_SATURN_REFERENCE_VIEWPORT'):env.pop(key,None)
    env.update(ALPHA_SATURN_FAST_DATA='1',ALPHA_SATURN_LAB_WIDTH='512',ALPHA_SATURN_LAB_FEATURES='7')
    commands=''.join(f"probe {ROOT/case['sequence']} {case['native_prefix']}\n" for case in data['cases'])+'quit\n'
    command=['/tmp/alpha-saturn-lab/native-lab',str(ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd'),
             str(ROOT/'cache/saturn/bios.bin'),str(ROOT/'tests/saturn_zero3_two_player_inputs.txt'),'1850000000']
    result=subprocess.run(command,cwd=ROOT,env=env,input=commands,capture_output=True,text=True)
    log=ROOT/'evidence/saturn_character_actions_native.log';log.write_text(result.stdout+result.stderr)
    if result.returncode:raise ValueError('Native action executable failed; retain diagnostics')
    if args.operation=='run-native':print(json.dumps(dict(native_log=str(log),comparison_pending=True)))
    else:record(log,'native')


if __name__=='__main__':main()
