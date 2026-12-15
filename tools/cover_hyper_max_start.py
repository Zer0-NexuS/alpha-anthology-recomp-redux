"""Seed the native targets of HYPER MAX's fingerprinted mode-start dispatch."""
import argparse
import hashlib
from pathlib import Path
import struct

PROGRAM_SHA256 = 'fdfbc649449808864e1fa3f9d4192691a2510c5f35490b9873b3559bc1fd828c'
START_DISPATCH = 0x0102A0
DISPATCH_BYTES = bytes.fromhex('102d c201 d040 303b 0006 4efb 0002')
BRANCH_OFFSETS = (0x12, 0x1a, 0x1a, 0x1a, 0x62, 0x84, 0xda)

def start_destinations(program):
    if hashlib.sha256(program).hexdigest() != PROGRAM_SHA256:
        raise ValueError('This is not the released HYPER MAX program')
    table = START_DISPATCH + len(DISPATCH_BYTES)
    if program[START_DISPATCH:table] != DISPATCH_BYTES:
        raise ValueError('HYPER MAX mode dispatch does not match its original instructions')
    offsets = struct.unpack_from('>7h', program, table)
    if offsets != BRANCH_OFFSETS:
        raise ValueError('HYPER MAX mode dispatch offsets changed')
    return {table + offset for offset in offsets}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--program', required=True, type=Path)
    parser.add_argument('--entries', required=True, type=Path)
    parser.add_argument('--out', required=True, type=Path)
    args = parser.parse_args()
    entries = {int(line.partition('#')[0],16) for line in args.entries.read_text().splitlines()
               if line.partition('#')[0].strip()}
    program = args.program.read_bytes()
    required = start_destinations(program)
    args.out.write_text(''.join(f'{pc:06x}\n' for pc in sorted(entries | required)))
    added = sorted(required - entries)
    print('HYPER MAX mode start targets added:', ' '.join(f'{pc:06X}' for pc in added) or 'none')

if __name__ == '__main__':
    main()
