#!/usr/bin/env python3
"""Build the read-only CHD analysis bridge from preserved source."""
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
src = root / 'third_party/libchdr'
out = root / 'build/tools'
out.mkdir(parents=True, exist_ok=True)
files = sorted((src / 'src').glob('*.c'))
files += [src / 'deps/lzma-25.01/src/LzmaDec.c', root / 'src/chd_bridge.c']
subprocess.run(['cc', '-std=gnu11', '-O2', '-fPIC', '-shared',
                '-DCHDR_SYSTEM_ZLIB', '-DCHDR_SYSTEM_ZSTD', '-D_FILE_OFFSET_BITS=64',
                '-I' + str(src / 'include'), '-I' + str(src / 'deps/lzma-25.01/include'),
                *map(str, files), '-lz', '-lzstd', '-lm', '-o', str(out / 'libalpha_chd.so')], check=True)
print(out / 'libalpha_chd.so')
