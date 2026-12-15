#!/usr/bin/env python3
"""Rebuild the master ZIP while retaining unchanged verified compressed members."""
import argparse
import copy
import hashlib
import json
from pathlib import Path
import shutil
import struct
import zipfile

from pack_source import ROOT, include


def digest(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--base', type=Path, required=True)
    p.add_argument('--output', type=Path, required=True)
    args = p.parse_args()
    base, output = args.base.resolve(), args.output.resolve()
    if base == output or output.is_relative_to(ROOT):
        raise ValueError('Use a separate output outside the source tree')
    output.parent.mkdir(parents=True, exist_ok=True)
    pending = output.with_suffix('.partial.zip')
    selected = [(f, f.relative_to(ROOT).as_posix()) for f in sorted(ROOT.rglob('*')) if f.is_file() and include(f)]
    manifest, reused, changed = [], 0, 0
    with zipfile.ZipFile(base) as old, zipfile.ZipFile(pending, 'w', zipfile.ZIP_DEFLATED, compresslevel=6, allowZip64=True) as new:
        prior = {r['path']: r for r in json.loads(old.read('Alpha_Anthology/CHECKPOINT_MANIFEST.json'))}
        for path, rel in selected:
            row = {'path': rel, 'bytes': path.stat().st_size, 'sha256': digest(path)}
            name = 'Alpha_Anthology/' + rel
            manifest.append(row)
            original = old.NameToInfo.get(name)
            if original is not None and prior.get(rel) == row and not original.flag_bits & 8:
                # Copy the original local header and compressed payload. Central-directory
                # offsets are rebuilt by zipfile; no duplicate/obsolete entry survives.
                old.fp.seek(original.header_offset)
                header = old.fp.read(30)
                if len(header) != 30 or header[:4] != b'PK\x03\x04':
                    raise ValueError('Invalid local ZIP header: ' + name)
                name_bytes, extra_bytes = struct.unpack_from('<HH', header, 26)
                remaining = name_bytes + extra_bytes + original.compress_size
                info = copy.copy(original)
                new.fp.seek(new.start_dir)
                info.header_offset = new.fp.tell()
                new.fp.write(header)
                while remaining:
                    block = old.fp.read(min(1 << 20, remaining))
                    if not block: raise ValueError('Truncated original ZIP member: ' + name)
                    new.fp.write(block); remaining -= len(block)
                new.filelist.append(info); new.NameToInfo[name] = info
                new._didModify = True; new.start_dir = new.fp.tell()
                reused += 1
            else:
                info = zipfile.ZipInfo(name, (2026, 12, 2, 0, 0, 0))
                info.compress_type = (zipfile.ZIP_LZMA if rel == 'cache/anthology/X_DATA.BIN' or path.suffix.lower() in {'.rgba', '.exe'} else zipfile.ZIP_DEFLATED)
                new.writestr(info, path.read_bytes()); changed += 1
        new.writestr('Alpha_Anthology/CHECKPOINT_MANIFEST.json', json.dumps(manifest, indent=2) + '\n')
    with zipfile.ZipFile(pending) as z:
        if len(z.namelist()) != len(set(z.namelist())): raise ValueError('Duplicate ZIP members')
        bad = z.testzip()
        if bad: raise ValueError('CRC mismatch: ' + bad)
        if len(z.namelist()) != len(manifest) + 1: raise ValueError('Unexpected member count')
    if pending.stat().st_size > 512 << 20:
        raise ValueError('Source exceeds the 512 MiB transfer limit')
    pending.replace(output)
    print(json.dumps({'path': str(output), 'bytes': output.stat().st_size, 'sha256': digest(output),
                      'files': len(manifest), 'reused_compressed_payloads': reused,
                      'changed_payloads': changed, 'crc_verified': True,
                      'playable_game_build': False}, indent=2))


if __name__ == '__main__':
    main()
