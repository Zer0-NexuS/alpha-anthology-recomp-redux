#!/usr/bin/env python3
"""Compile a strict native CPU bring-up check from the generated Alpha 3 C++."""
import argparse
import concurrent.futures
import hashlib
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--generated', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--compiler', default='g++')
    p.add_argument('--jobs', type=int, default=2)
    args = p.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    base = ROOT / 'third_party/cps2recomp'
    sources = sorted(args.generated.glob('native_*.cpp')) + [base / 'runtime/recomp.cpp',
              base / 'machine/m68k.cpp', ROOT / 'tests/ro3_execution.cpp']
    if not sources or not (args.generated / 'native_table.cpp').exists():
        raise ValueError('Generated native code is required')
    flags = ['-std=c++20', '-O1', '-g0', '-ffunction-sections', '-fdata-sections',
             '-DCPS2RECOMP_STRICT_NATIVE', '-I' + str(base / 'runtime'), '-I' + str(args.generated)]

    def compile_one(source):
        obj = args.work / (source.stem + '.o')
        signature = hashlib.sha256(source.read_bytes() + repr(flags).encode()).hexdigest()
        stamp = obj.with_suffix('.sha256')
        if not obj.exists() or not stamp.exists() or stamp.read_text() != signature:
            subprocess.run([args.compiler, *flags, '-c', str(source), '-o', str(obj)], check=True)
            stamp.write_text(signature)
        return obj

    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        objects = list(pool.map(compile_one, sources))
    subprocess.run([args.compiler, *map(str, objects), '-Wl,--gc-sections', '-o',
                    str(args.work / 'ro3_execution_check')], check=True)
    print(args.work / 'ro3_execution_check')


if __name__ == '__main__':
    main()
