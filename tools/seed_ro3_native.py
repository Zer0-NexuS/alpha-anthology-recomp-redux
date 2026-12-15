#!/usr/bin/env python3
"""Collect recovered entry points and pointers that target known instruction starts.

The recovered instruction map constrains the scan, avoiding speculative decoding
of inline data. Candidates still require strict execution coverage and comparison.
"""
import json
import argparse
from pathlib import Path
import re
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--module',choices=['ro1','ro3','ro4','ro5','ro6','ro7','ro8','ro9'],default='ro3')
    args = parser.parse_args()
    p = ROOT/('cache/anthology/recovered_'+args.module)
    code = {int(line.split()[0],16) for line in (p/'carte_image.txt').read_text().splitlines()
            if re.match(r'^[0-9a-f]{6} ',line)}
    original = {int(s,16) for s in (p/'entries.txt').read_text().split()}
    program = (p/'program.bin').read_bytes()
    pointers = {struct.unpack_from('>I',program,i)[0] for i in range(0,len(program)-3,2)} & code
    # The recovery map precedes hand-written helper replacement. Its old starts
    # may now be operand words inside a replacement instruction, so exclude them.
    sys.path.insert(0, str(ROOT/'third_party/cps2recomp/tools'))
    import recomp
    baseline, _, _ = recomp.discover(program, sorted(original), len(program), tables=False)
    operands = {at for insn in baseline.values() for at in range(insn.addr+2, insn.addr+insn.length, 2)}
    rejected = pointers & operands
    pointers -= operands
    entries = original | pointers
    # Retain relative switch-table targets only when the recovery map and the
    # actual replacement instruction boundaries both support the address.
    table_entries = set()
    for _ in range(16):
        discovered, _, _ = recomp.discover(program, sorted(entries), len(program), tables=False)
        interiors = {at for insn in discovered.values() for at in range(insn.addr+2, insn.addr+insn.length, 2)}
        found = set(recomp.find_tables(program, discovered, len(program))) & code
        fresh = found - interiors - entries
        if not fresh: break
        table_entries |= fresh
        entries |= fresh
    else:
        raise ValueError('Relative-table discovery did not reach a fixed point')
    (p/'entries_complete.txt').write_text(''.join(f'{e:06x}\n' for e in sorted(entries)),encoding='utf-8')
    result = dict(recovered_instruction_starts=len(code), original_entries=len(original),
                  validated_pointer_candidates=len(pointers), rejected_replaced_instruction_interiors=len(rejected), total_entries=len(entries),
                  relative_table_targets_added=len(table_entries),
                  caveat='Candidate targets are known instruction starts; execution coverage remains trace-specific.')
    (ROOT/f'evidence/{args.module}_entry_seeds.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result))

if __name__ == '__main__': main()
