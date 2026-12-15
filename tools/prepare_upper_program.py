#!/usr/bin/env python3
"""Retain Upper's recovered program and exact external sections for native AOT."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct

ROOT = Path(__file__).resolve().parents[1]
PROGRAM_FILES = ['sz3ud.03c', 'sz3ud.04c', 'sz3.05c', 'sz3.06c',
                 'sz3.07c', 'sz3.08c', 'sz3.09c', 'sz3.10b']

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--recovery', type=Path, required=True)
    p.add_argument('--output', type=Path, default=ROOT/'cache/anthology/recovered_ro5')
    a = p.parse_args()
    a.output.mkdir(parents=True, exist_ok=True)
    parts = [(a.recovery/'roms_ro5/sfa3ud'/n).read_bytes() for n in PROGRAM_FILES]
    if any(len(b) != 0x80000 for b in parts):
        raise ValueError('Upper recovery requires eight complete program sections')
    swapped = b''.join(parts)
    program = bytearray(len(swapped)); program[::2] = swapped[1::2]; program[1::2] = swapped[::2]
    (a.output/'program.bin').write_bytes(program)
    extra = bytearray(b'\xff'*0x500000)
    sections = []
    for s in (a.recovery/'ext_liste.txt').read_text().split():
        base = int(s, 16)
        b = (a.recovery/f'ext_{s}.bin').read_bytes()
        if base < 0xA00000 or base + len(b) > 0xF00000:
            raise ValueError('External Upper section exceeds checked mapping')
        if any(base < old['base']+old['bytes'] and old['base'] < base+len(b) for old in sections):
            raise ValueError('Overlapping Upper sections')
        extra[base-0xA00000:base-0xA00000+len(b)] = b
        sections.append(dict(base=base, bytes=len(b), sha256=hashlib.sha256(b).hexdigest()))
        shutil.copy2(a.recovery/f'ext_{s}.bin', a.output/f'ext_{s}.bin')
    (a.output/'program_extra.bin').write_bytes(extra)
    end = max(s['base']+s['bytes'] for s in sections)
    image = bytearray(b'\xff'*end); image[:len(program)] = program; image[0xA00000:] = extra[:end-0xA00000]
    (a.output/'program_aot.bin').write_bytes(image)
    for name in ['carte_image.txt', 'chutes.json', 'ext_liste.txt']:
        shutil.copy2(a.recovery/name, a.output/name)
    entries = {v[0] for v in struct.iter_unpack('>I', program[4:0x400]) if 0 < v[0] < len(program) and not v[0]&1}
    (a.output/'entries.txt').write_text(''.join(f'{v:06x}\n' for v in sorted(entries)))
    result = dict(module=350, game='Street Fighter Alpha 3 Upper', program_sha256=hashlib.sha256(program).hexdigest(),
                  program_bytes=len(program), external_sections=sections,
                  aot_sha256=hashlib.sha256(image).hexdigest(), initial_vector_entries=len(entries),
                  source_module_sha256='da459df4a2fe73b4ad12253938ba10b0b1c4e8710a167566cb78423833491c8d',
                  scope='Distinct recovered Upper instruction image; execution and original behavior still require validation')
    (ROOT/'evidence/upper_program_recovery.json').write_text(json.dumps(result, indent=2)+'\n')
    print(json.dumps(result, indent=2))

if __name__ == '__main__': main()
