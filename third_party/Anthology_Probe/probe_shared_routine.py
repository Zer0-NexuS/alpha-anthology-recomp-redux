"""Execute one shared Anthology routine with a small scalar MIPS interpreter.

Usage: python probe_shared_routine.py Alpha_3_Upper_Extracted_Data.zip
This is a bounded analysis experiment, not a PS2 emulator, behavior extractor,
68000 translator or playable game. Unsupported instructions fail explicitly.
"""
import hashlib
import json
import struct
import sys
import zipfile


MASK64 = (1 << 64) - 1


def signed(value, bits):
    value &= (1 << bits) - 1
    return value - (1 << bits) if value & (1 << (bits - 1)) else value


def run(code, initial_memory):
    registers = [0] * 32
    memory = dict(initial_memory)
    writes = []
    returning = False
    for pc in range(0, len(code), 4):
        ins = struct.unpack_from('<I', code, pc)[0]
        op, rs, rt, rd, funct = ins >> 26, (ins >> 21) & 31, (ins >> 16) & 31, (ins >> 11) & 31, ins & 63
        imm = ins & 65535
        finish = returning
        address = (registers[rs] + signed(imm, 16)) & 0xffffffff
        if ins == 0:
            pass
        elif op == 15:  # LUI, sign extended to 64-bit
            registers[rt] = signed(imm << 16, 32) & MASK64
        elif op == 9:  # ADDIU, 32-bit result, sign extended
            registers[rt] = signed(registers[rs] + signed(imm, 16), 32) & MASK64
        elif op == 35:  # LW
            word = int.from_bytes(bytes(memory[address + n] for n in range(4)), 'little')
            registers[rt] = signed(word, 32) & MASK64
        elif op == 32:  # LB
            registers[rt] = signed(memory[address], 8) & MASK64
        elif op == 40:  # SB
            memory[address] = registers[rt] & 255
            writes.append((address, memory[address]))
        elif op == 0 and funct == 36:  # AND
            registers[rd] = registers[rs] & registers[rt]
        elif op == 0 and funct == 8 and rs == 31:  # JR RA; execute its delay slot
            returning = True
        else:
            raise NotImplementedError(f'Unsupported instruction {ins:08x} at block offset {pc:x}')
        registers[0] = 0
        if finish:
            return memory, writes
    raise ValueError('Routine did not return with a delay slot')


def main():
    with zipfile.ZipFile(sys.argv[1]) as z:
        base = z.read('Alpha_3_Upper/family_reference/X_0253.dec')
        upper = z.read('Alpha_3_Upper/game_specific/X_0350.dec')
    # File offsets; no unverified MWo3 load-address assumption is needed here.
    begin, end = 0x4710, 0x4734
    code = upper[begin:end]
    if code != base[begin:end]:
        raise ValueError('Shared-routine premise is false for these files')
    expected_code = bytes.fromhex('0070033c1810638c200065240000a480feff0324241883000000a3a00800e00300000000')
    if code != expected_code:
        raise ValueError('Unexpected routine bytes')
    pointer_slot, target = 0x70001018, 0x10000
    for value in range(256):
        memory = {pointer_slot + n: v for n, v in enumerate(target.to_bytes(4, 'little'))}
        memory[target + 0x20] = value
        actual, writes = run(code, memory)
        expected = dict(memory)
        expected[target + 0x20] = value & 0xfe
        if actual != expected or writes != [(target + 0x20, value & 0xfe)]:
            raise AssertionError(f'Behavior mismatch for input {value}')
    print(json.dumps({
        'module_sha256': {'base': hashlib.sha256(base).hexdigest(), 'upper': hashlib.sha256(upper).hexdigest()},
        'file_offset': hex(begin), 'bytes': len(code),
        'same_bytes_in_base_and_upper': True,
        'recovered_memory_effect': 'mem8[mem32_le[0x70001018] + 0x20] &= 0xFE',
        'tested_input_values': 256, 'passed': 256,
        'limitations': [
            'Helper role and character association are unidentified.',
            'This does not prove that an intact Upper 68000 ROM is present.',
            'No matching original CPS2 routine was established in this probe.',
            'The interpreter supports only the instruction subset exercised by this routine.',
            'Recovery of complete character state machines and a 68000 backend remain unimplemented.'
        ]}, indent=2))


if __name__ == '__main__':
    main()
