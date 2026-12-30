#!/usr/bin/env python3
"""Check inputs or cross-compile a v1.3 Windows x64 target. See docs/BUILD_V1_3.md."""

import argparse
import ctypes
import hashlib
import importlib.util
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SDK = ROOT / 'third_party/RecompHostKit/vendor/windows'
AOT = ROOT / 'cache/aot'
NATIVE = ROOT / 'PrivateRestore/CurrentNative'
RECEIPT = ROOT / 'PrivateRestore/receipts/AlphaAnthology.build.json'
GAMES = ('gold', 'hyper', 'alpha', 'alpha2', 'zero2alpha', 'gemfighter', 'hyper_max')
OWN_SOUND = {'gold', 'hyper', 'alpha', 'gemfighter'}
# The earlier collection receipt covers the original sound units only.
SOUND_DIGESTS = {
    'alpha3_finisher_sound': '0e31640181488ad781c019abc32b05458539f15c4d67486aec2a628b175a3cc1',
    'upper_finisher_sound': '647a5e2827f9656b19d0d5c1bb49b174936ee3654ec8d293712edcd3a4943322',
}


def check_sound(folder, expected):
    names = ['z80_000.cpp', 'z80_001.cpp', 'z80_decl.h', 'z80_table.cpp']
    if sorted(p.name for p in folder.iterdir()) != names:
        raise ValueError(f'Incomplete or unexpected sound units in {folder}')
    digest = hashlib.sha256()
    for name in names:
        digest.update(hashlib.sha256((folder / name).read_bytes()).digest())
    if digest.hexdigest() != expected:
        raise ValueError(f'Finisher sound differs from v1.3 in {folder}')


def drivers(toolchain):
    # Preserve the driver symlink names. LLVM-MinGW dispatches on argv[0].
    name = 'x86_64-w64-mingw32-clang'
    found = toolchain / 'bin' / name if toolchain else shutil.which(name)
    if not found:
        return None, None
    cc = Path(found)
    return cc.absolute(), cc.absolute().with_name(name + '++')


def prerequisites(target, cc, cxx):
    problems = []
    if sys.version_info < (3, 11):
        problems.append('Use Python 3.11 or later.')
    if sys.platform != 'linux':
        problems.append('Run on Linux or inside WSL2 with the Linux LLVM-MinGW package.')
    if sys.flags.optimize or os.environ.get('PYTHONOPTIMIZE', '') not in ('', '0'):
        problems.append('Enable Python assertions. Remove -O and unset PYTHONOPTIMIZE.')
    if target == 'collection' and any(c.isspace() for c in str(ROOT)):
        problems.append('Use a checkout path without whitespace for the dependency reader.')
    for driver in (cc, cxx):
        if driver is None:
            problems.append('Missing x86_64-w64-mingw32-clang on PATH. Set --toolchain to the LLVM-MinGW root.')
            break
        if not driver.is_file() or not os.access(driver, os.X_OK):
            problems.append(f'Missing compiler {driver.name}. Set --toolchain to the LLVM-MinGW root.')
        else:
            triple = subprocess.check_output([driver, '-dumpmachine'], text=True).strip()
            if not triple.startswith('x86_64-') or not ('mingw' in triple or 'windows' in triple):
                problems.append(f'Expected a Windows x64 compiler, got {triple} from {driver.name}.')

    files = [SDK / 'include/sodium.h', SDK / 'include/sodium/version.h', SDK / 'lib/libsodium.a']
    folders = []
    if target == 'collection':
        if importlib.util.find_spec('numpy') is None:
            problems.append('Missing Python package numpy.')
        try:
            ctypes.CDLL('libzstd.so.1')
        except OSError:
            problems.append('Missing libzstd.so.1. Install the host zstd runtime.')
        files += [SDK / 'include/SDL3/SDL.h', SDK / 'lib/libSDL3.dll.a', RECEIPT,
                  ROOT / 'evidence/anthology_afs_manifest.json', ROOT / 'cache/anthology/X_DATA.BIN',
                  ROOT / 'cache/anthology/system/SYSDATA.dec', ROOT / 'cache/anthology/system/SLUS_213.17',
                  ROOT / 'cache/oracle/alpha2/original_state.p2s', NATIVE / 'mix/mix-aot.json',
                  ROOT / 'licenses/A3MX/Native_Layout_Source/stage_art_envelopes.h']
        files += [ROOT / 'cache/menu/native-options' / f'{game}-frames.bin'
                  for game in ('alpha3', 'upper', 'hyper')]
        folders += [AOT, NATIVE / 'mix/main', NATIVE / 'mix/sound']
        folders += [NATIVE / name for name in SOUND_DIGESTS]
    problems += [f'Missing file {p.relative_to(ROOT)}' for p in files if not p.is_file()]
    problems += [f'Missing directory {p.relative_to(ROOT)}' for p in folders if not p.is_dir()]
    return problems


def collection_args(frontend_only):
    args = ['--app', '--vendor', SDK, '--sdl-library', SDK / 'lib/libSDL3.dll.a',
            '--sodium-library', SDK / 'lib/libsodium.a', '--restored-receipt', RECEIPT,
            '--generated', AOT / 'ro3', '--sound-generated', NATIVE / 'alpha3_finisher_sound',
            '--additional-generated', AOT / 'upper_linked',
            '--additional-sound', NATIVE / 'upper_finisher_sound']
    for game in GAMES:
        sound = AOT / f'{game}_sound_linked' if game in OWN_SOUND else '-'
        args += ['--linked-game', game, AOT / f'{game}_linked', sound]
    args += ['--linked-game', 'sfz3mix', NATIVE / 'mix/main', NATIVE / 'mix/sound']
    if frontend_only:
        args.append('--frontend-only')
    return args


def run_build(cmd, env, exe):
    """Keep failed or stale links out of the expected output path."""
    if exe is None:
        subprocess.run(cmd, cwd=ROOT, check=True, env=env)
        return
    from build_cache_guard import verify_link
    try:
        subprocess.run(cmd, cwd=ROOT, check=True, env=env)
        record = verify_link(exe)
    except (Exception, KeyboardInterrupt):
        outputs = [path for path in (exe, exe.with_suffix('.build.json')) if path.is_file()]
        if outputs:
            backup = Path(tempfile.mkdtemp(prefix='unverified-', dir=exe.parent))
            for path in outputs:
                path.rename(backup / path.name)
            print(f'Set aside unverified output in {backup}', file=sys.stderr)
        raise
    print(f"Verified {exe.relative_to(ROOT)}  SHA-256 {record['artifact_sha256']}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('target', choices=['launcher', 'collection'])
    parser.add_argument('--toolchain', type=Path, help='LLVM-MinGW directory containing bin/ (default PATH)')
    parser.add_argument('--jobs', type=int, default=4, help='parallel compiler processes (default 4)')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--check', action='store_true', help='check prerequisites without building')
    mode.add_argument('--frontend-only', action='store_true', help='prepare collection and compile four key units')
    args = parser.parse_args()
    collection = args.target == 'collection'
    if args.frontend_only and not collection:
        parser.error('--frontend-only is specific to collection')
    if args.jobs < 1:
        parser.error('--jobs must be positive')
    cc, cxx = drivers(args.toolchain)
    problems = prerequisites(args.target, cc, cxx)
    if problems:
        sys.exit('Build prerequisites missing or invalid\n  ' + '\n  '.join(problems) +
                 '\nSee docs/BUILD_V1_3.md for setup.')
    if collection:
        for name, digest in SOUND_DIGESTS.items():
            check_sound(NATIVE / name, digest)
        if args.check:
            from build_board_check import verify_restored_frames, verify_restored_generated_cache
            from prepare_sfz3mix import verify_aot
            verify_restored_generated_cache(RECEIPT)
            verify_aot(NATIVE / 'mix/main', NATIVE / 'mix/sound')
            for game, revision in [('alpha3', 181), ('upper', 182), ('hyper', 183)]:
                verify_restored_frames(game, revision)
    if args.check:
        print(f'{args.target} prerequisites passed. No build performed.')
        return

    work = ROOT / 'build/v13' / args.target
    script = 'build_board_check.py' if collection else 'build_disc_edition.py'
    cmd = [sys.executable, '-B', ROOT / 'tools' / script, '--compiler', cxx if collection else cc,
           '--work', work, '--jobs', str(args.jobs)]
    if collection:
        cmd.extend(collection_args(args.frontend_only))
    env = dict(os.environ, PYTHONDONTWRITEBYTECODE='1')
    # Legacy preparation scripts use python3. Keep them in the active virtual environment.
    env['PATH'] = str(Path(sys.executable).parent) + os.pathsep + env.get('PATH', os.defpath)
    exe = work / ('AlphaAnthology.exe' if collection else 'AlphaAnthologyDisc.exe')
    run_build(cmd, env, None if args.frontend_only else exe)


if __name__ == '__main__':
    try:
        main()
    except subprocess.CalledProcessError as exc:
        sys.exit(f'Build command failed with exit code {exc.returncode}. See diagnostics above.')
    except (OSError, ValueError, KeyError) as exc:
        sys.exit(f'Build stopped. {exc}')
