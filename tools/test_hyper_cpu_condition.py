"""Execute the emitted HYPER AI code against both fighter work areas."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys

from unicorn import Uc, UC_ARCH_M68K, UC_HOOK_CODE, UC_MODE_BIG_ENDIAN
from unicorn.m68k_const import (
    UC_CPU_M68K_M68000, UC_M68K_REG_A0, UC_M68K_REG_A1, UC_M68K_REG_A5, UC_M68K_REG_A6,
    UC_M68K_REG_A7, UC_M68K_REG_D0, UC_M68K_REG_PC, UC_M68K_REG_SR,
)


core = Path("audit/base/Alpha_Anthology/third_party/hsfa/tools/greffe-arcade/construction/ro9a41/greffe/max")
sys.path.insert(0, str(core))
from hyper_max_cpu import _table_target, install_condition


def compile_hooks(reference, slots):
    program = reference / "roms_ro9/sfa3ud/sz3ud.03c"
    words = program.read_bytes()
    image = bytearray(words[i ^ 1] for i in range(len(words)))
    # First program segment contains the original interpreter. Use an empty
    # developer segment at the same address range as the real extension.
    image.extend(bytes(0x400000 - len(image)))
    sites = {0x07CE38: 0x13BD0, 0x08BE04: 0x1583E}

    def site(data, address, expected, name):
        here = sites[address]
        assert data[here:here + len(expected) // 2] == bytes.fromhex(expected), name
        return here

    class Reserve:
        address = 0x3B7200

        def prend(self, words, name):
            start = self.address
            data = struct.pack(">" + "H" * len(words), *words)
            assert not any(image[start:start + len(data)]), name
            image[start:start + len(data)] = data
            self.address += len(data)
            return start

    gate = sites[0x07CE38]
    table = gate + 14
    same = _table_target(image, table, 0)
    rng_condition = _table_target(image, table, 2)
    trampoline = _table_target(image, table, 40)
    rng = struct.unpack_from(">I", image, rng_condition + 2)[0]
    resume = same + 18 + struct.unpack_from(">h", image, same + 18)[0]
    skip = same + 24 + struct.unpack_from(">h", image, same + 24)[0]
    native = struct.unpack_from(">I", image, trampoline + 2)[0]
    scan = sites[0x08BE04] - 2
    hooks = install_condition(image, Reserve(), site, slots)
    return image, (gate, scan, rng, resume, skip, native), hooks


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--candidate", type=Path, help="Path to a complete b9 output")
    parser.add_argument("--slots", default="26,27,2d,2e", help="Hexadecimal combat IDs")
    args = parser.parse_args()
    root = Path("audit/reference")
    reference = root / "hsfa_output/hsfa-travail/travail/greffe_arcade/constructions/ro9a41_max_fige/b9"
    slots = tuple(int(slot, 16) for slot in args.slots.split(","))
    image, (gate, scan, rng, resume, skip, native), hooks = compile_hooks(reference, slots)
    if args.candidate:
        segments = ["sz3ud.03c", "sz3ud.04c", "sz3.05c", "sz3.06c", "sz3.07c",
                    "sz3.08c", "sz3.09c", "sz3.10b"]
        raw = b"".join((args.candidate / "roms_ro9/sfa3ud" / segment).read_bytes()
                       for segment in segments)
        image = bytearray(raw[i ^ 1] for i in range(len(raw)))
        assert image[0x15172:0x15176] == bytes.fromhex("102e0103")
        assert image[scan:scan + 2] == b"\x4e\xf9"
        trampoline = _table_target(image, gate + 14, 40)
        assert image[trampoline:trampoline + 2] == b"\x4e\xf9"
        hooks = (struct.unpack_from(">I", image, trampoline + 2)[0],
                 struct.unpack_from(">I", image, scan + 2)[0])
    m = Uc(UC_ARCH_M68K, UC_MODE_BIG_ENDIAN)
    m.ctl_set_cpu_model(UC_CPU_M68K_M68000)
    m.mem_map(0, 0x400000)
    m.mem_write(0, bytes(image))
    m.mem_map(0xFF0000, 0x10000)
    script = 0xFFE000
    stack = 0xFFF000
    dice = 0
    outcome = 0
    rng_calls = 0

    def intercept(cpu, address, _size, _):
        nonlocal rng_calls, outcome
        if address == rng:
            rng_calls += 1
            sp = cpu.reg_read(UC_M68K_REG_A7)
            link = int.from_bytes(cpu.mem_read(sp, 4), "big")
            cpu.reg_write(UC_M68K_REG_A7, sp + 4)
            cpu.reg_write(UC_M68K_REG_D0, dice | 0xA500)
            cpu.reg_write(UC_M68K_REG_PC, link)
        elif address in (resume, skip, native, scan + 10):
            outcome = address
            cpu.emu_stop()

    m.hook_add(UC_HOOK_CODE, intercept)

    toggle_cases = 0
    if args.candidate:
        # Native Versus copies both configured Human/COM bytes from A5 to the
        # corresponding fighter. Exercise them independently with all pairs.
        assert image[0x17218:0x17224] == bytes.fromhex("1b6dc31105241b6dc3100924")
        for slot in slots:
            for p1 in (0, 1):
                for p2 in (0, 1):
                    m.reg_write(UC_M68K_REG_A5, 0xFF8000)
                    m.mem_write(0xFF8503, bytes([slot]))
                    m.mem_write(0xFF8903, bytes([slot]))
                    m.mem_write(0xFF4310, bytes([p2, p1]))
                    m.mem_write(0xFF8524, b"\xff")
                    m.mem_write(0xFF8924, b"\xff")
                    m.emu_start(0x17218, 0x17224, count=2)
                    assert m.mem_read(0xFF8524, 1) == bytes([p1])
                    assert m.mem_read(0xFF8924, 1) == bytes([p2])
                    assert m.mem_read(0xFF8503, 1) == bytes([slot])
                    assert m.mem_read(0xFF8903, 1) == bytes([slot])
                    toggle_cases += 1

    def run(side, slot, operand, start, result, end, rng_expected):
        nonlocal outcome, rng_calls
        outcome = rng_calls = 0
        m.reg_write(UC_M68K_REG_SR, 0x2700)
        m.reg_write(UC_M68K_REG_A7, stack)
        m.reg_write(UC_M68K_REG_A0, script)
        m.reg_write(UC_M68K_REG_A1, 0xFFA000)
        fighter = (0xFF8400, 0xFF8800)[side]
        m.reg_write(UC_M68K_REG_A6, fighter)
        # The shipped table reader loads +$103. Use a decoy in the adjacent
        # byte so a test cannot succeed on the wrong identity field.
        m.mem_write(fighter + 0x102, bytes([0x26 if slot == 0 else 0, slot]))
        m.mem_write(script, struct.pack(">HHH", 0x50, operand, 0))
        m.emu_start(start, 0, count=128)
        assert outcome == result and rng_calls == rng_expected, (side, slot, dice, operand, outcome)
        assert m.reg_read(UC_M68K_REG_A0) == script + end, (hex(start), side, slot)
        assert m.reg_read(UC_M68K_REG_A1) == 0xFFA000
        assert m.reg_read(UC_M68K_REG_A7) == stack

    for side in (0, 1):
        for slot in slots:
            for dice in range(32):
                for operand in range(32):
                    run(side, slot, operand, gate, resume if operand >= dice else skip, 4, 1)
            run(side, slot, 0, scan, scan + 10, 4, 0)
        run(side, 0, 0, gate, native, 2, 0)
        run(side, 0, 0, scan, scan + 10, 6, 0)

    receipt = {
        "test": "M68000 instruction execution of the HYPER CPU condition and skip hooks",
        "complete_reference_binary": bool(args.candidate),
        "both_fighter_work_areas": ["0xff8400", "0xff8800"],
        "tested_fighter_slots": [f"0x{s:02x}" for s in slots],
        "condition_evaluations": 2 * len(slots) * 32 * 32,
        "imported_skip_cases": 2 * len(slots),
        "original_roster_passthrough_cases": 4,
        "original_versus_human_com_configurations": toggle_cases,
        "hook_addresses_for_test": [f"0x{p:06x}" for p in hooks],
        "cpu_rng_stubbed_with_each_low_five_bit_value": True,
        "test_image_sha256": hashlib.sha256(image).hexdigest(),
        "native_hyper_match_verified": False,
    }
    print(json.dumps(receipt, indent=2))


if __name__ == "__main__":
    main()
