#!/usr/bin/env python3
"""Rebuild the pinned internal SDL capture/controller SDK (not a deliverable)."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tarfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--cmake', default='cmake')
    p.add_argument('--jobs', type=int, default=2)
    args = p.parse_args()
    sdk = ROOT / 'cache/validation-sdk'
    manifest = json.loads((sdk / 'SDK_MANIFEST.json').read_text())
    archive = sdk / manifest['source_archive']
    if hashlib.sha256(archive.read_bytes()).hexdigest() != manifest['source_sha256']:
        raise ValueError('SDL source fingerprint mismatch')
    work = ROOT / 'build/sdl-validation'
    source = work / 'SDL3-3.4.20'
    if not source.is_dir():
        with tarfile.open(archive) as f:
            f.extractall(work, filter='data')
    native = work / 'native'
    options = ['-D' + k + '=' + ('ON' if v else 'OFF')
               for k, v in manifest['options'].items()]
    subprocess.run([args.cmake, '-S', str(source), '-B', str(native),
                    '-DCMAKE_BUILD_TYPE=Release', *options], check=True)
    subprocess.run([args.cmake, '--build', str(native), '-j', str(args.jobs)], check=True)
    target = sdk / 'lib/libSDL3.so.0'
    shutil.copyfile(native / 'libSDL3.so', target)
    manifest['library_sha256'] = hashlib.sha256(target.read_bytes()).hexdigest()
    (sdk / 'SDK_MANIFEST.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print(target)


if __name__ == '__main__':
    main()
