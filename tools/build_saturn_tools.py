#!/usr/bin/env python3
"""Build pinned offline Saturn inspectors. This does not build a playable game."""
import hashlib
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def main():
    source = ROOT / 'third_party/SaturnRecomp'
    record = json.loads((ROOT / 'evidence/saturn_recomp_reference.json').read_text())
    for row in record['source_files']:
        if hashlib.sha256((source / row['path']).read_bytes()).hexdigest() != row['sha256']:
            raise ValueError('Pinned reference changed: ' + row['path'])
    out = ROOT / 'build/saturn/tools'
    out.mkdir(parents=True, exist_ok=True)
    decoder = source / 'external/sh2-recomp-core/common/sh2_decoder.c'
    commands = [
        ['cc', '-std=gnu11', '-O2', '-Wall', '-Wextra', '-I' + str(source / 'recompiler/include'),
         *map(str, [source / 'recompiler/src/main.c', source / 'recompiler/src/disc.c',
                    source / 'recompiler/src/game_config.c', decoder]),
         '-o', str(out / 'saturn-inspect')],
        ['cc', '-std=gnu11', '-O2', str(source / 'tests/dump_all.c'), str(decoder),
         '-o', str(out / 'sh2-dump')]]
    for command in commands:
        subprocess.run(command, check=True)
    report = dict(commit=record['commit'], commands=commands,
                  purpose='Offline inspection and decoder checks only', playable_game_build=False,
                  binaries=[dict(path=p.relative_to(ROOT).as_posix(), bytes=p.stat().st_size,
                                 sha256=hashlib.sha256(p.read_bytes()).hexdigest())
                            for p in [out / 'saturn-inspect', out / 'sh2-dump']])
    (ROOT / 'evidence/saturn_tools_build.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
