#!/usr/bin/env python3
"""Check nested original action pointers against the native link target map."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
from verified_module import load_module
from recover_alpha2_program import PROFILES

ROOT=Path(__file__).resolve().parents[1]

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--game',choices=PROFILES,default='alpha2')
    p.add_argument('--output',type=Path)
    a=p.parse_args();config=PROFILES[a.game];_,source=load_module(config['module'])
    directory=ROOT/('cache/anthology/recovered_'+config['name'])
    output=a.output or directory/'action_vectors.bin'
    program=(directory/'program.bin').read_bytes()
    profile=json.loads((ROOT/f'evidence/{a.game}_program_recovery.json').read_text())
    if hashlib.sha256(program).hexdigest()!=profile['program_sha256']:
        raise ValueError('Action check program differs from the recovered identity')
    root=struct.unpack_from('<%dI'%config['action_count'],source,config['action_root']-0x1F0000)
    if list(root)!=profile['shared_action_tables']:raise ValueError('Action root changed')
    links={k:v for k,v in struct.iter_unpack('>II',program[0x3C0000:0x3E0000]) if k}
    entries=[]
    for line in (directory/'carte_image.txt').read_text().splitlines():
        row=line.split()
        if len(row)>=2:
            try:
                if int(row[1],16)==config['action_dispatch']:entries.append(int(row[0],16))
            except ValueError:pass
    if len(entries)!=1:raise ValueError('Missing original action dispatcher')
    cases=[]
    for character,table in enumerate(root):
        for action in range(1,14):
            original=struct.unpack_from('<I',source,table-0x1F0000+4*action)[0]
            if not 0x2135A0<=original<0x1F0000+config['header'][3]:continue
            if original not in links:raise ValueError('Original action target has no native link')
            cases.append((character,action,links[original]))
    if a.game=='alpha2' and len(cases)!=309:raise ValueError('Original action inventory changed')
    fixture=b'ALP2ACT1'+struct.pack('<II',entries[0],len(cases))
    fixture+=b''.join(struct.pack('<III',*case) for case in cases)
    output.parent.mkdir(parents=True,exist_ok=True);output.write_bytes(fixture)
    report=dict(game=a.game,source_module=config['module'],source_sha256=profile['source_sha256'],
        program_sha256=profile['program_sha256'],source_root=config['action_root'],
        native_entry=entries[0],case_count=len(cases),cases=cases,
        fixture_sha256=hashlib.sha256(fixture).hexdigest(),
        scope=f'Original nonzero action targets in the first 13 selectors of {len(root)} character rows; callee gameplay is a separate check')
    (ROOT/f'evidence/{a.game}_action_vectors.json').write_text(json.dumps(report,indent=2)+'\n')
    print(f'{len(cases)} original action pointer vectors: {output}')

if __name__=='__main__':main()
