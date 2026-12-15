#!/usr/bin/env python3
"""Rebuild the Allegrex analysis tool; Windows is the only delivery target."""
import argparse
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True)
    parser.add_argument('--windows', action='store_true')
    args = parser.parse_args()
    src = ROOT / 'third_party/psprecomp'
    tool = src / 'tools/allegrexrecomp'
    sources = sorted(tool.glob('*.c')) + sorted((tool / 'crypto').glob('*.c')) + [src / 'src/cpu.c']
    directory = ROOT / 'build' / ('windows' if args.windows else 'tools')
    directory.mkdir(parents=True, exist_ok=True)
    output = directory / ('AllegrexRecomp.exe' if args.windows else 'allegrexrecomp')
    flags = ['-std=gnu11', '-O2', '-I' + str(src / 'include'), '-I' + str(tool)]
    flags += ['-static', '-D_WIN32_WINNT=0x0a00', '-Wl,--no-insert-timestamp'] if args.windows else ['-lm']
    subprocess.run([args.compiler, *flags, *map(str, sources), '-o', str(output)], check=True)
    print(output)


if __name__ == '__main__':
    main()
