#!/usr/bin/env python3
"""Rebuild the RC 1.2 Windows collection with the verified owner inputs."""

import argparse
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', type=Path, required=True)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--jobs', type=int, default=4)
    parser.add_argument('--mix-aot', type=Path)
    args = parser.parse_args()
    sdk = ROOT/'third_party/RecompHostKit/vendor/windows'
    parameters = [
        '--app', '--compiler', str(args.compiler.absolute()), '--work', str(args.work.resolve()),
        '--jobs', str(args.jobs), '--vendor', str(sdk), '--sdl-library', str(sdk/'lib/libSDL3.dll.a'),
        '--sodium-library', str(sdk/'lib/libsodium.a'),
        '--restored-receipt', 'PrivateRestore/receipts/AlphaAnthology.build.json',
        '--generated', 'cache/aot/ro3', '--sound-generated', 'cache/aot/ro3_sound',
        '--additional-generated', 'cache/aot/upper_linked', '--additional-sound', 'cache/aot/upper_sound_linked',
    ]
    for game, sound in [('gold', True), ('hyper', True), ('alpha', True), ('alpha2', False),
                        ('zero2alpha', False), ('gemfighter', True), ('hyper_max', False)]:
        parameters += ['--linked-game', game, f'cache/aot/{game}_linked',
                       f'cache/aot/{game}_sound_linked' if sound else '-']
    if args.mix_aot:
        mix=args.mix_aot.resolve()
        parameters += ['--linked-game','sfz3mix',str(mix/'main'),str(mix/'sound')]
    subprocess.run([sys.executable, str(ROOT/'tools/build_board_check.py'), *parameters], cwd=ROOT, check=True)


if __name__ == '__main__':
    main()
