#!/usr/bin/env python3
"""A shared backward state must not hide a MIX switch's forward handler."""
from pathlib import Path
import struct
import sys

sys.dont_write_bytecode=True
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from audit_sfz3mix_native_tables import signed_switch_targets
import m68k
import recomp


def fixture(offsets):
    program=bytearray(0x2000);base=0x1000
    program[base-8:base]=bytes.fromhex('323b00064efb1002')
    struct.pack_into('>'+str(len(offsets))+'h',program,base,*offsets)
    instructions={pc:m68k.decode(program,pc) for pc in (base-8,base-4)}
    return program,instructions,base


program,instructions,base=fixture((6,-0x64,-0x5e))
assert recomp.find_tables(program,instructions,len(program))==[]
assert signed_switch_targets(program,instructions)=={base+6,base-0x64,base-0x5e}
program,instructions,base=fixture((6,0x1c,0x22))
assert signed_switch_targets(program,instructions)==set(recomp.find_tables(program,instructions,len(program)))
program,instructions,base=fixture((-0x9a,-0x82,-0x5e))
program[base+6:base+10]=bytes.fromhex('102e0007')
assert signed_switch_targets(program,instructions)=={base-0x9a,base-0x82,base-0x5e}
program[base-6:base-4]=bytes.fromhex('0008')
instructions[base-8]=m68k.decode(program,base-8)
assert not signed_switch_targets(program,instructions)
print('MIX_SIGNED_SWITCH_TABLES_PASS backward_entries=true all_backward=true forward_unchanged=true matching_load_required=true')
