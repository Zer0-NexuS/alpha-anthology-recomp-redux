#!/usr/bin/env python3
"""Build the downloadable Windows x64 disc-import UI from source."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
from pathlib import Path
import subprocess

from build_cache_guard import compiler_identity, file_records, record_link, record_object, verify_link

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', type=Path, required=True)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--jobs', type=int, default=4)
    parser.add_argument('--ready-edition', action='store_true', help='Build the verification-only launcher for prebuilt players')
    args = parser.parse_args()
    cc = args.compiler.absolute()
    cxx = cc.with_name(cc.name + '++')
    work = args.work.resolve()
    work.mkdir(parents=True, exist_ok=True)
    library = ROOT / 'third_party/libchdr'
    vendor = ROOT / 'third_party/RecompHostKit/vendor/windows'
    common = [
        '-O2', '-D_FILE_OFFSET_BITS=64', '-ffunction-sections', '-fdata-sections',
        '-I'+str(library/'include'), '-I'+str(library/'deps/lzma-25.01/include'),
    ]
    c_sources = [
        *sorted((library/'src').glob('*.c')),
        library/'deps/lzma-25.01/src/LzmaDec.c',
        library/'deps/miniz-3.1.1/miniz.c',
        library/'deps/zstd-1.5.7/zstddeclib.c',
    ]
    cxx_sources = [ROOT/'src/disc_edition'/name for name in ('media.cpp', 'launcher.cpp')]
    identities = {compiler: compiler_identity(str(compiler)) for compiler in (cc, cxx)}

    def compile_source(source):
        obj = work/(source.stem+'.o')
        depfile = obj.with_suffix('.d')
        if source.suffix == '.c':
            compiler, options = cc, ['-std=gnu11']
        else:
            compiler = cxx
            options = ['-std=c++20', '-DSODIUM_STATIC', '-DMINIZ_NO_ZLIB_COMPATIBLE_NAMES',
                       '-I'+str(vendor/'include')]
            if args.ready_edition and source.name == 'launcher.cpp':
                options.append('-DALPHA_READY_EDITION')
        before = file_records([source, compiler])
        key = hashlib.sha256(identities[compiler] + repr(common + options).encode()).hexdigest()
        subprocess.run([str(compiler), *common, *options, '-MMD', '-MF', str(depfile),
                        '-c', str(source), '-o', str(obj)], check=True)
        record_object(obj, key, source, depfile, before)
        return obj

    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        objects = list(pool.map(compile_source, c_sources + cxx_sources))
    exe = work/'AlphaAnthologyDisc.exe'
    sodium = vendor/'lib/libsodium.a'
    link = [str(cxx), '-static', '-municode', '-mwindows', '-Wl,--gc-sections,--no-insert-timestamp',
            *map(str, objects), str(sodium), '-lcomctl32', '-lcomdlg32', '-lshell32', '-lgdi32',
            '-lbcrypt', '-ladvapi32', '-lws2_32', '-o', str(exe)]
    record_link(exe, str(cxx), link, objects, [sodium])
    verify_link(exe)
    print(exe, flush=True)


if __name__ == '__main__':
    main()
