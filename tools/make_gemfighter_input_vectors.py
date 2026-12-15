#!/usr/bin/env python3
"""Locate the checked original player-input call bridges for native tests."""
import hashlib
import json
from pathlib import Path
import struct
import sys

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'third_party/cps2recomp/tools'))
import m68k

directory=ROOT/'cache/anthology/recovered_ro7'
program=(directory/'program.bin').read_bytes()
report=json.loads((ROOT/'evidence/gemfighter_program_recovery.json').read_text())
if hashlib.sha256(program).hexdigest()!=report['program_sha256']:raise ValueError('Gem Fighter input-test program identity changed')
if report['native_input_masks']['values']!=[0,0x100,0x200,0x400,0x300,0x500,0x600,0x700]:
    raise ValueError('Gem Fighter original three-button masks changed')
rows=[line.split(maxsplit=2) for line in (directory/'carte_image.txt').read_text().splitlines()]
targets=[]
for source in report['player_input_callbacks']:
    matches=[int(r[0],16) for r in rows if int(r[1],16)==source]
    if len(matches)!=1:raise ValueError('Original Gem Fighter input call map changed')
    insn=m68k.decode(program,matches[0])
    if not insn or insn.flow not in ('call','branch') or insn.target is None:raise ValueError('Original input bridge lacks its direct call or tail branch')
    target=insn.target
    if program[target:target+8]!=bytes.fromhex('48e7c000102d0066'):raise ValueError('Gem Fighter Start/input bridge fingerprint changed')
    targets.append(target)
directions=[0,1,2,2,4,5,6,6,8,9,10,10,8,9,10,10]
fixture=b'GEMINP02'+struct.pack('<3I',*targets,report['direction_normalizer']['native'])+struct.pack('<16H',*directions)
(directory/'input_vectors.bin').write_bytes(fixture)
(ROOT/'evidence/gemfighter_input_vectors.json').write_text(json.dumps(dict(
    program_sha256=report['program_sha256'],original_sites=report['player_input_callbacks'],native_entries=targets,
    source_words=report['player_input_sources'],start_byte=report['start_byte'],destinations=report['player_input_destinations'],
    fixture_sha256=hashlib.sha256(fixture).hexdigest(),input_bridge_cases=512,direction_normalizer_cases=256,
    scope='All 16 direction patterns, eight three-button patterns and two Start states; both input bridges and original direction normalizer'),indent=2)+'\n')
print('Gem Fighter original player-input bridges:',[hex(x) for x in targets])
