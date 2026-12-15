#!/usr/bin/env python3
"""Retain HYPER's distinct disc-only recovered instructions.

The original Anthology audio backend consumes original command IDs. The
pinned recovery's optional QSound restoration is retained as reference, and
its 70-word delta is checked, but is not used with the original audio backend.
"""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct

ROOT = Path(__file__).resolve().parents[1]
PROGRAM_FILES = ['sz3ud.03c', 'sz3ud.04c', 'sz3.05c', 'sz3.06c',
                 'sz3.07c', 'sz3.08c', 'sz3.09c', 'sz3.10b']
SOURCE_SHA = '4ae0a7353287d5bdc3cbf915b6ef50765a66dcdeb18dce4ef0582dbc58ef9f43'
SOUND_SHA = '75a9510840fff64b47bf3ac4fbe734b240a0394c7e273394525703a7ab6ab0e5'
PROGRAM_SHA = 'e1a91fadc8214068c938e92673e1c74966fe0fc51bf6d1324535baeeb6bf22d9'
EXTERNAL_BASE = 0x940000


def digest(data):
    return hashlib.sha256(data).hexdigest()


def read_program(recovery):
    parts = [(recovery / 'roms_ro9/sfa3ud' / n).read_bytes() for n in PROGRAM_FILES]
    if any(len(part) != 0x80000 for part in parts):
        raise ValueError('HYPER requires all eight complete program sections')
    swapped = b''.join(parts)
    program = bytearray(len(swapped))
    program[::2], program[1::2] = swapped[1::2], swapped[::2]
    return bytes(program)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--assets', type=Path, required=True)
    parser.add_argument('--original-recovery', type=Path, required=True)
    parser.add_argument('--output', type=Path, default=ROOT/'cache/anthology/recovered_ro9')
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    work = args.assets/'hsfa-travail'
    recovery = args.original_recovery
    original = (ROOT/'cache/anthology/modules/X_0544.dec').read_bytes()
    corrected = (work/'cache/modules_son/ro9_usa_prog68k.bin').read_bytes()
    if digest(original) != SOURCE_SHA or digest(corrected) != SOUND_SHA:
        raise ValueError('HYPER source or pinned sound-restoration identity changed')
    changes = [i for i in range(0, len(original), 4)
               if original[i:i+4] != corrected[i:i+4]]
    if len(original) != len(corrected) or len(changes) != 70:
        raise ValueError('Unexpected HYPER sound-restoration delta')
    program = read_program(recovery)
    if digest(program) != PROGRAM_SHA:
        raise ValueError('HYPER recovered instruction identity changed')
    sound_reference = read_program(work/'travail/mame_ro9')
    # Keep both maps: differences from the independent disc-only recovery are
    # recorded, never mislabeled as byte-identical independent verification.
    (args.output/'program.bin').write_bytes(program)
    extra = bytearray(b'\xff'*(0xF00000-EXTERNAL_BASE))
    sections = []
    for name in (recovery/'ext_liste.txt').read_text(encoding='utf-8').split():
        base = int(name, 16)
        data = (recovery/f'ext_{name}.bin').read_bytes()
        if base < EXTERNAL_BASE or base+len(data) > 0xF00000:
            raise ValueError('HYPER external section exceeds its checked mapping')
        if any(base < old['base']+old['bytes'] and old['base'] < base+len(data)
               for old in sections):
            raise ValueError('Overlapping HYPER external sections')
        extra[base-EXTERNAL_BASE:base-EXTERNAL_BASE+len(data)] = data
        sections.append(dict(base=base, bytes=len(data), sha256=digest(data)))
        shutil.copy2(recovery/f'ext_{name}.bin', args.output/f'ext_{name}.bin')
    if [section['base'] for section in sections] != [0x940000, 0xC84000]:
        raise ValueError('Unexpected HYPER external-section layout')
    (args.output/'program_extra.bin').write_bytes(extra)
    end = max(section['base']+section['bytes'] for section in sections)
    image = bytearray(b'\xff'*end)
    image[:len(program)] = program
    image[EXTERNAL_BASE:] = extra[:end-EXTERNAL_BASE]
    (args.output/'program_aot.bin').write_bytes(image)
    for name in ['carte_image.txt', 'chutes.json', 'ext_liste.txt', 'audit_exacts.txt']:
        shutil.copy2(recovery/name, args.output/name)
    shutil.copy2(work/'cache/son_hyper/correctif_module.tsv', args.output/'sound_module_delta.tsv')
    entries = {v[0] for v in struct.iter_unpack('>I', program[4:0x400])
               if 0 < v[0] < len(program) and not v[0]&1}
    (args.output/'entries.txt').write_text(''.join(f'{v:06x}\n' for v in sorted(entries)), encoding='utf-8')
    result = dict(module=544, game='Hyper Street Fighter Alpha (Anthology)',
                  source_module_sha256=SOURCE_SHA, sound_restored_module_sha256=SOUND_SHA,
                  sound_restored_mips_words=len(changes),
                  optional_qsound_reference_program_sha256=digest(sound_reference),
                  recovered_program_delta_bytes=sum(a!=b for a,b in zip(program, sound_reference)),
                  original_anthology_audio=True, optional_qsound_restoration_active=False,
                  program_sha256=digest(program), program_bytes=len(program),
                  external_base=EXTERNAL_BASE, external_sections=sections,
                  aot_sha256=digest(image), initial_vector_entries=len(entries),
                  scope='Original disc-only HYPER VERSUS recovery for original Anthology audio; no Arcade/MAX graft. Native execution and original behavior remain separate validation gates.')
    (ROOT/'evidence/hyper_program_recovery.json').write_text(json.dumps(result, indent=2)+'\n', encoding='utf-8')
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
