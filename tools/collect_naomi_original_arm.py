#!/usr/bin/env python3
"""Merge observed original game sound code only after every opcode matches its input."""
import argparse,hashlib,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('trace',type=Path)
    p.add_argument('--reference-build',type=Path,required=True)
    p.add_argument('--json-map',action='store_true',help='Read the strict reference observer\'s game-only PC/opcode map')
    p.add_argument('--report',type=Path,default=ROOT/'evidence/naomi_original_arm_code.json')
    a=p.parse_args();raw=a.trace.read_bytes()
    image=(ROOT/'cache/oracle/naomi/aica/reset_0_frame_704.arm.bin').read_bytes()
    expected='1b1b017027253b51a528f658d82a300a5ba269e1489b3721038c54485d9bacb4'
    if hashlib.sha256(image).hexdigest()!=expected:raise ValueError('Original sound image differs')
    observed={}
    records=([dict(image='game',pc=pc,opcode=opcode) for pc,opcode in json.loads(raw).items()]
             if a.json_map else [json.loads(row) for row in raw.splitlines()])
    for r in records:
        if r['image']!='game':continue
        pc,opcode=int(r['pc'],0),int(r['opcode'],0)
        if pc&3 or pc<0 or pc+4>len(image) or int.from_bytes(image[pc:pc+4],'little')!=opcode:
            raise ValueError('Observed original game code differs: '+r['pc'])
        key=f'0x{pc:08x}';value=f'0x{opcode:08x}'
        if key in observed and observed[key]!=value:raise ValueError('Conflicting code')
        observed[key]=value
    target=ROOT/'cache/aot/naomi_arm_game/boot_trace.json'
    rows=json.loads(target.read_text());before=len(rows)
    for pc,opcode in observed.items():
        if pc in rows and rows[pc]!=opcode:raise ValueError('Existing code differs')
        rows[pc]=opcode
    target.write_text(json.dumps(dict(sorted(rows.items())),indent=2)+'\n')
    retained=ROOT/('cache/oracle/naomi/aica/original_game_code_map.json' if a.json_map else
                   'cache/oracle/naomi/aica/original_game_code.jsonl')
    retained.write_bytes(raw)
    report=dict(original_reference=json.loads(a.reference_build.read_text()),observed_game_locations=len(observed),
        previous_locations=before,union_locations=len(rows),all_opcodes_match_original=True,
        trace_sha256=hashlib.sha256(raw).hexdigest(),image_sha256=expected,
        trace_scope='Private reference code observation; every instruction matches the retained original game sound image',
        interactive_gameplay_acceptance=False)
    a.report.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
