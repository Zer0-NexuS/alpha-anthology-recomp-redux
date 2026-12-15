"""Seed and verify all stage-intro destinations for the released HYPER MAX program."""

import argparse
import hashlib
from pathlib import Path
import re
from struct import unpack_from


PROGRAM_SHA256 = "fdfbc649449808864e1fa3f9d4192691a2510c5f35490b9873b3559bc1fd828c"
EXTENSION_SHA256 = "1898db7d886e27adac5de309862eac68fa07611fd777189aaf854580b88e14bc"
STAGE_TABLES = (
    (0x0A22C8, 40),
    (0x0A2F46, 40),
    (0x05CF8C, 6),  # In-match stage effects.
)
EXTENSION_TABLES = (
    (0x9DE120, 47),  # Stage objects.
    (0x9E0C80, 40),  # Stage camera and background handlers.
    (0x9E0DA0, 40),  # Stage-specific animations.
    (0x9DE3C0, 6),   # Animated stage object layers.
)
REFERENCE = Path(__file__).resolve().parents[1] / "reference/hyper_max_stage_native_entries.txt"

# HYPER MAX uses a second copy of HYPER's camera routine during battle.
STAGE_CAMERA_SITES = (
    (0x0A3ABC, 0x4A2DB1C5, "CameraBegin", 45509, 0),
    (0x0A3B10, 0x302E0046, "RightEnd", 70, 12),
    (0x0A3B3A, 0x302E0044, "LeftEnd", 68, 12),
)
STAGE_CAMERA_HOOKS = {address + offset for address, *_ in STAGE_CAMERA_SITES for offset in (0, 4)}
VERSUS_FIGHTER_HOOKS = {
    0x018654: 0x1B500503,
    0x018674: 0x1B500903,
    0x018694: 0x1B500D03,
    0x0186B4: 0x1B501103,
}


def read_entries(path):
    return {int(entry, 16) for line in path.read_text(encoding="ascii").splitlines()
            if (entry := line.partition("#")[0].strip())}


def stage_dispatch_targets(program, extension):
    targets = {table + offset for table, count in STAGE_TABLES
               for offset in unpack_from(f">{count}h", program, table)}
    # The translated object table stores the low word before the high word.
    for table, count in EXTENSION_TABLES:
        for index in range(count):
            low, high = unpack_from(">HH", extension, table + index * 4)
            targets.add(high << 16 | low)
    return targets


def verify_native_stage_entries(aot):
    table = (aot / "native_table.cpp").read_text()
    compiled = {int(pc, 16) for pc in re.findall(r"\{0x([0-9A-Fa-f]+),\s*(?:hyper_max_)?fn_", table)}
    hooks = {int(pc, 16) for pc in re.findall(r"0x([0-9A-Fa-f]+)", table.split("kHooks[] = {")[1].split("}")[0])}
    required_hooks = STAGE_CAMERA_HOOKS | VERSUS_FIGHTER_HOOKS.keys()
    missing = (read_entries(REFERENCE) - compiled) | (required_hooks - (hooks & compiled))
    if missing:
        addresses = ", ".join(f"{pc:06X}" for pc in sorted(missing))
        raise ValueError(f"Regenerate HYPER MAX native stage entries. Missing {addresses}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("program", "program-extra", "entries", "out"):
        parser.add_argument("--" + name, required=True, type=Path)
    parser.add_argument("--hooks", type=Path, help="Existing translated HYPER MAX hooks")
    parser.add_argument("--hooks-out", type=Path, help="Hook list for the camera-enabled build")
    args = parser.parse_args()
    program = args.program.read_bytes()
    extension = args.program_extra.read_bytes()
    if (hashlib.sha256(program).hexdigest() != PROGRAM_SHA256
            or hashlib.sha256(extension).hexdigest() != EXTENSION_SHA256):
        raise ValueError("Expected the released HYPER MAX program and extension")
    required = read_entries(REFERENCE)
    if stage_dispatch_targets(program, extension) - required:
        raise ValueError("The HYPER MAX stage reference is missing dispatch targets")
    seeds = read_entries(args.entries)
    args.out.write_text("".join(f"{pc:06x}\n" for pc in sorted(seeds | required)))
    if args.hooks or args.hooks_out:
        if not (args.hooks and args.hooks_out):
            parser.error("--hooks and --hooks-out must be supplied together")
        for address, opcode, *_ in STAGE_CAMERA_SITES:
            if unpack_from(">I", program, address)[0] != opcode:
                raise ValueError(f"HYPER MAX battle camera fingerprint differs at {address:06x}")
        for address, opcode in VERSUS_FIGHTER_HOOKS.items():
            if unpack_from(">I", program, address)[0] != opcode:
                raise ValueError(f"HYPER MAX versus fighter fingerprint differs at {address:06x}")
        args.hooks_out.write_text("".join(
            f"{pc:06x}\n" for pc in sorted(read_entries(args.hooks) | STAGE_CAMERA_HOOKS | VERSUS_FIGHTER_HOOKS.keys())))
    print(f"HYPER MAX stage dispatch: {len(required)} native targets, "
          f"{len(required - seeds)} added to the entry list")


if __name__ == "__main__":
    main()
