#!/usr/bin/env python3
"""Regenerate Alpha 3 sound AOT with the Super Combo finish routine."""

from hashlib import file_digest
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
PROGRAM_SHA256 = '50df03344cf604262fd98f8157b4bb96de5806ef0be5d3cf9f9140b30b5c5b35'
BASELINE_TABLE_SHA256 = 'b2932b52604ae39e55bf394654e752566736f4967b04cffe62650a486a1051a5'
FINISHER_ENTRY = 0x0CA4
# These starts are reached from existing control flow. Seeding them explicitly
# moves their routines earlier and changes the restored dispatch grouping.
DISCOVERED_STARTS = {0x1270, 0x1276, 0x127F}
UNIT_NAMES = ('z80_000.cpp', 'z80_001.cpp', 'z80_decl.h', 'z80_table.cpp')


def sha(path):
    with path.open('rb') as stream:
        return file_digest(stream, 'sha256').hexdigest()


def dispatch(path):
    return {int(address, 16): int(routine, 16) for address, routine in
            re.findall(r'\{0x([0-9A-Fa-f]+), zfn_([0-9A-Fa-f]+)\}', path.read_text())}


def generate(program, entries, destination):
    seeds = destination.with_suffix('.entries')
    seeds.write_text(''.join(f'{entry:04x}\n' for entry in sorted(entries)))
    subprocess.run([sys.executable, str(ROOT/'third_party/cps2recomp/tools/recompz80.py'),
                    '--program', str(program), '--entries', str(seeds),
                    '--out', str(destination), '--strict-native'], check=True)


def units(directory):
    return {name: sha(directory/name) for name in UNIT_NAMES}


def prepare(program, baseline, output):
    if sha(program) != PROGRAM_SHA256 or sha(baseline/'z80_table.cpp') != BASELINE_TABLE_SHA256:
        raise ValueError('Use the original RC 1.2 Alpha 3 sound program and verified sound cache')
    original = dispatch(baseline/'z80_table.cpp')
    seeds = original.keys() - DISCOVERED_STARTS
    output = output.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix='alpha3-sound-', dir=output.parent) as temporary:
        before, after = Path(temporary)/'baseline', Path(temporary)/'finisher'
        generate(program, seeds, before)
        if units(before) != units(baseline):
            raise ValueError('The Alpha 3 sound recipe did not reproduce the verified baseline')
        generate(program, seeds | {FINISHER_ENTRY}, after)
        patched = dispatch(after/'z80_table.cpp')
        if (patched.keys() - original.keys() != {0x0CA4, 0x0CAA}
                or original.keys() - patched.keys()
                or any(patched[pc] != native for pc, native in original.items() if pc != 0x0CBE)):
            raise ValueError('The regenerated Alpha 3 sound code changed unrelated dispatch targets')
        if output.exists():
            if set(p.name for p in output.iterdir()) != set(UNIT_NAMES) or units(output) != units(after):
                raise ValueError('Use a new work directory for this Alpha 3 sound build')
        else:
            after.rename(output)
    print(f'Alpha 3 sound hotfix: {len(original)} retained targets, two finisher targets added', flush=True)
    return output
