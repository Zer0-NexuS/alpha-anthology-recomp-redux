#!/usr/bin/env python3
"""Map stock HYPER's audited camera sites by translated source address."""
from pathlib import Path
import argparse
import hashlib
import re
import subprocess
import sys

from hyper_max_stage_entries import STAGE_CAMERA_HOOKS, STAGE_CAMERA_SITES, VERSUS_FIGHTER_HOOKS

def read_map(path):
    return [(int(pc, 16), int(source, 16)) for pc, source in
            re.findall(r'^([0-9a-f]+) ([0-9a-f]+) ', path.read_text(), re.M)]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--program', type=Path, required=True)
    p.add_argument('--stock-map', type=Path, required=True)
    p.add_argument('--max-map', type=Path, required=True)
    p.add_argument('--wide-header', type=Path, required=True)
    p.add_argument('--entries', type=Path, nargs='+', required=True)
    p.add_argument('--output', type=Path, required=True)
    p.add_argument('--recompiler', type=Path)
    a = p.parse_args()
    a.output.mkdir(parents=True, exist_ok=True)
    stock = dict(read_map(a.stock_map))
    max_rows = {}
    for pc, source in read_map(a.max_map):
        max_rows.setdefault(source, set()).add(pc)
    program = a.program.read_bytes()
    wide = a.wide_header.read_text().split('inline constexpr Site ro9Sites[] = {', 1)[1].split('};', 1)[0]
    ruler = []
    hooks = set()
    for pc, fingerprint, operands in re.findall(r'\{0x([0-9A-F]+),0x([0-9A-F]+),([^}]+)\}', wide):
        expected = bytes.fromhex(fingerprint)
        source = stock[int(pc, 16)]
        candidates = [at for at in max_rows.get(source, ()) if program[at:at+4] == expected]
        if len(candidates) != 1:
            raise ValueError(f'Expected one wide site for HYPER source {source:x}')
        at, = candidates
        ruler.append(f'    {{0x{at:06X},0x{fingerprint},{operands}}},')
        hooks.update((at, at+4))
    if len(ruler) != 38:
        raise ValueError('Unexpected HYPER wide-site count')
    for at, fingerprint, op, operand, cycles in STAGE_CAMERA_SITES:
        if program[at:at+4] != fingerprint.to_bytes(4, 'big'):
            raise ValueError(f'HYPER MAX battle camera fingerprint differs at {at:06x}')
        ruler.append(f'    {{0x{at:06X},0x{fingerprint:08X},Op::{op},0,{operand},{cycles}}},')
    hooks.update(STAGE_CAMERA_HOOKS)
    for address, opcode in VERSUS_FIGHTER_HOOKS.items():
        if program[address:address+4] != opcode.to_bytes(4, 'big'):
            raise ValueError(f'HYPER MAX versus fighter fingerprint differs at {address:06x}')
        hooks.add(address)
    (a.output / 'wide_hyper_max_sites.h').write_text(
        '#pragma once\nnamespace alpha::arena {\ninline constexpr Site hyperMaxSites[] = {\n'
        + '\n'.join(ruler) + '\n};\n}\n', encoding='utf-8')
    def selector_table(source, lead):
        candidates = [pc for pc in max_rows.get(source, ()) if program[pc:pc+len(lead)] == lead]
        if len(candidates) != 1:
            raise ValueError(f'Cannot resolve selector table at source {source:x}')
        end = candidates[0] + len(lead)
        return int.from_bytes(program[end:end+4], 'big') & 0xffffff

    frame_guard = 0x0953DC
    if program[frame_guard:frame_guard+8] != bytes.fromhex('303b00064efb0002'):
        raise ValueError('HYPER MAX frame dispatch fingerprint differs')
    hooks.add(frame_guard)
    reaction_guard = 0x015BA2
    if program[reaction_guard:reaction_guard+8] != bytes.fromhex('323b00084ebb1004'):
        raise ValueError('HYPER MAX reaction dispatch fingerprint differs')
    if program[0x015BAC:0x015BB4] != bytes.fromhex('00080008001a0028'):
        raise ValueError('HYPER MAX reaction table fingerprint differs')
    hooks.add(reaction_guard)
    grid = selector_table(0x319A54, bytes.fromhex('2f0841f9'))
    versions = selector_table(0x31AE78, bytes.fromhex('41f9'))
    (a.output / 'hyper_max_identity.h').write_text(
        '#pragma once\nnamespace alpha {\ninline constexpr char hyperMaxProgramSHA[] = "'
        + hashlib.sha256(program).hexdigest() + '";\n'
        + f'inline constexpr unsigned hyperMaxSelectorGrid = 0x{grid:X};\n'
        + f'inline constexpr unsigned hyperMaxVersions = 0x{versions:X};\n'
        + '}\n', encoding='utf-8')
    destinations = {int(line, 16) for path in a.entries for line in path.read_text().splitlines() if line.strip()}
    destinations.add(0x015B9E)  # Existing neutral reaction path.
    entry_path, hook_path = a.output / 'entries.txt', a.output / 'hooks.txt'
    for path, values in ((entry_path, destinations), (hook_path, hooks)):
        path.write_text(''.join(f'{value:06x}\n' for value in sorted(values)), encoding='utf-8')
    if a.recompiler:
        subprocess.run([sys.executable, str(a.recompiler), '--program', str(a.program), '--entries', str(entry_path),
                        '--hooks', str(hook_path), '--out', str(a.output / 'aot'), '--no-tables'], check=True)


if __name__ == '__main__':
    main()
