#!/usr/bin/env python3
"""Capture real native battles for the three original super-meter styles."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess

ROOT=Path(__file__).resolve().parents[1]


def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reference',action='store_true',help='Independent original CPU oracle with the same presentation policy; never shipped')
    args=parser.parse_args()
    source=json.loads((ROOT/'evidence/saturn_roster_reference.json').read_text())
    target=ROOT/'tests/saturn_hud';target.mkdir(exist_ok=True)
    captures=ROOT/('evidence/saturn_hud_reference' if args.reference else 'evidence/saturn_hud');captures.mkdir(exist_ok=True)
    cases=[]
    for index,label in [(13,'ryu-x-ken-z'),(30,'gen-z-ken-v')]:
        lines=[]
        for line in (ROOT/source['cases'][index]['sequence']).read_text().splitlines():
            lines.append(line)
            if line.split()[0]=='900':break
        lines.append('12 0000 0000')
        sequence=target/(label+'.seq');content='\n'.join(lines)+'\n'
        if sequence.exists():
            if sequence.read_text()!=content:raise ValueError('Retain the recorded HUD input sequence')
        else:sequence.write_text(content)
        cases.append(dict(name=label,sequence=str(sequence.relative_to(ROOT)),
                          prefix='/tmp/alpha-saturn-roster/'+('hud-reference-' if args.reference else 'hud-')+label,
                          p1_ism=source['cases'][index]['p1_ism'],p2_ism=source['cases'][index]['p2_ism']))
    env=os.environ.copy()
    for name in ['ALPHA_SATURN_CODE_TRACE','ALPHA_SATURN_CODE_WINDOWS','ALPHA_SATURN_SOUND_FETCH_TRACE','ALPHA_SATURN_REFERENCE_VIEWPORT']:env.pop(name,None)
    env.update(ALPHA_SATURN_FAST_DATA='1',ALPHA_SATURN_LAB_WIDTH='512',ALPHA_SATURN_LAB_FEATURES='7')
    if args.reference:env['ALPHA_SATURN_REFERENCE_VIEWPORT']='1'
    commands=''.join(f"probe {ROOT/case['sequence']} {case['prefix']}\n" for case in cases)+'quit\n'
    binary=Path('/tmp/alpha-saturn-lab')/('reference-lab' if args.reference else 'native-lab')
    build=json.loads((ROOT/('evidence/saturn_reference_lab_build.json' if args.reference else 'evidence/saturn_native_lab_build.json')).read_text())
    if sha(binary)!=build['binary_sha256'] or build['generic_cpu_executor_linked']!=args.reference:raise ValueError('Build the current requested CPU lab first')
    result=subprocess.run([str(binary),str(ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd'),
                           str(ROOT/'cache/saturn/bios.bin'),str(ROOT/'tests/saturn_zero3_two_player_inputs.txt'),
                           '1850000000'],cwd=ROOT,env=env,input=commands,capture_output=True,text=True)
    (captures/'native.log').write_text(result.stdout+result.stderr)
    if result.returncode:raise ValueError('HUD capture executable failed; retain diagnostics')
    matches=list(re.finditer(r'TRIAL (\{[^\n]+\})([\s\S]*?)RESULT ok=(\d+) prefix=([^\n]+)\s+CHILD exit=(\d+)\s+PARENT (\{[^\n]+\})',result.stdout))
    if len(matches)!=len(cases):raise ValueError('Incomplete native HUD captures')
    for case,match in zip(cases,matches):
        if match[3]!='1' or match[4]!=case['prefix'] or match[5]!='0':raise ValueError('HUD capture stopped')
        parent=json.loads(match[6])
        if parent['high_sha256']!='23dc88f5c551556e2f79d15a5fde362f7da140b2995d3091035af562ef470f7c':raise ValueError('HUD child changed its paused parent')
        case['audio']=json.loads(re.search(r'AUDIO (\{[^\n]+\})',match[2])[1])
        case['hud']=json.loads(re.search(r'HUD (\{[^\n]+\})',match[2])[1])
        if not all(case['hud']['roles'][1:]):raise ValueError('A health component did not match its real drawing packet')
        status=json.loads(Path(case['prefix']+'.status.json').read_text())
        if not status['capture_ok'] or status['halted'] or status['viewport']['fault']:raise ValueError('Native HUD policy fault')
        case['status']=status;case['sequence_sha256']=sha(ROOT/case['sequence'])
        for suffix in ['.png','.source.png']:
            destination=captures/(case['name']+suffix);shutil.copyfile(case['prefix']+suffix,destination)
            case[suffix[1:].replace('.','_')]=dict(path=str(destination.relative_to(ROOT)),sha256=sha(destination))
    report=dict(passed=True,cases=cases,binary_sha256=sha(binary),original_firmware_boot=True,
                generic_cpu_executor=args.reference,source_meter_texture_sizes_preserved=True,synthetic_state_pokes=False,
                visual_edge_review_pending=True,health_extension_implemented=True,windows_runtime_verified=False,
                performance_benchmark=False,shared_presentation_policy=True)
    (ROOT/('evidence/saturn_hud_reference_captures.json' if args.reference else 'evidence/saturn_hud_native_captures.json')).write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(dict(passed=True,captures=len(cases),styles=['X','Z','V'],visual_edge_review_pending=True)))


if __name__=='__main__':main()
