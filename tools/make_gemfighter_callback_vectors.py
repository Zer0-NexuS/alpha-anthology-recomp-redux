#!/usr/bin/env python3
"""Verify all original leaf callback targets and retain their exact effects."""
import hashlib
import json
from pathlib import Path
import struct

ROOT=Path(__file__).resolve().parents[1]
directory=ROOT/'cache/anthology/recovered_ro7'
program=(directory/'program.bin').read_bytes()
profile=json.loads((ROOT/'evidence/gemfighter_program_recovery.json').read_text())
if hashlib.sha256(program).hexdigest()!=profile['program_sha256']:raise ValueError('Gem Fighter callback program identity differs')
links={k:v for k,v in struct.iter_unpack('>II',program[0x3C0000:0x3E0000]) if k}
known={int(line.split()[0],16) for line in (directory/'carte_image.txt').read_text().splitlines()}
cases=[]
for original,item in sorted(profile['verified_data_referenced_leaf_entries'].items()):
    entry=links.get(int(original,16))
    if entry not in known:raise ValueError('Original leaf callback lacks a recovered instruction target: '+original)
    cases.append((entry,item['actor_state'],item['parameter'],int(original,16)))
fixture=b'GEMLEAF1'+struct.pack('<I',len(cases))+b''.join(struct.pack('<4I',*c) for c in cases)
(directory/'callback_vectors.bin').write_bytes(fixture)
(ROOT/'evidence/gemfighter_callback_vectors.json').write_text(json.dumps(dict(
    program_sha256=profile['program_sha256'],cases=cases,case_count=len(cases),
    fixture_sha256=hashlib.sha256(fixture).hexdigest(),
    scope='Data-referenced original complete leaf state setters, verified against their source effects and recovered link targets'),indent=2)+'\n')
print(len(cases),'original Gem Fighter leaf callback vectors')
