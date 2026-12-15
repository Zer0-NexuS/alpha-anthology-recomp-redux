#!/usr/bin/env python3
"""Create one source/rebuild-cache checkpoint without redundant disc copies."""
import argparse
import hashlib
import json
from pathlib import Path
import zipfile

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT.parent / 'Alpha_Anthology_Master_Source.zip'


def include(path):
    rel = path.relative_to(ROOT)
    if rel.as_posix()=='CHECKPOINT_MANIFEST.json':
        return False  # an extracted checkpoint's old manifest is regenerated
    if any(part in {'.git', '__pycache__', '.pytest_cache'} for part in rel.parts):
        return False
    if rel.parts[:2] == ('build', 'windows'):
        return path.suffix.lower() == '.exe'
    if rel.parts[0] == 'build':
        return False
    if rel.parts[:3] == ('cache', 'anthology', 'modules'):
        return False  # recreated byte-for-byte from the retained X_DATA cache
    if rel.parts[:2]==('cache','aot') and len(rel.parts)>2 and rel.parts[2].endswith('_linked'):
        return False  # exact symbol-only transforms of retained per-game AOT
    if rel.parts[:2] == ('cache','anthology') and path.name == 'program_aot.bin':
        return False  # regenerated from source image, extension and checked helper
    if 'screenshots' in rel.parts and rel.parts[0] == 'third_party':
        return False
    if rel.parts[0] == 'third_party' and path.suffix.lower() in {'.mp4', '.webm', '.gif'}:
        return False
    if rel.as_posix() == 'evidence/source_checkpoint_receipt.json':
        return False  # this archive's receipt is written after packing
    return True


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path,default=OUTPUT)
    output=parser.parse_args().output.resolve()
    if output.is_relative_to(ROOT):raise ValueError('Archive output must be outside the source tree')
    output.parent.mkdir(parents=True,exist_ok=True)
    selected = [(p, p.relative_to(ROOT).as_posix()) for p in sorted(ROOT.rglob('*')) if p.is_file() and include(p)]
    # Preserve exact generated code without another uncompressed source tree.
    for folder, destination in [('ro3-aot-complete', 'cache/aot/ro3'), ('ro3-z80-aot', 'cache/aot/ro3_sound')]:
        generated = Path('/tmp/alpha-anthology')/folder
        if generated.is_dir():
            selected += [(p, destination+'/'+p.name) for p in sorted(generated.iterdir())
                         if p.suffix in {'.cpp','.h'}]
    # A resumed master may already contain cache/aot. Prefer the current
    # generated file once, rather than creating duplicate ZIP member names.
    selected = [(path,name) for name,path in sorted({name:path for path,name in selected}.items())]
    manifest = []
    temporary = output.with_suffix('.partial.zip')
    with zipfile.ZipFile(temporary, 'w', zipfile.ZIP_DEFLATED, compresslevel=6, allowZip64=True) as archive:
        for path, name in selected:
            data = path.read_bytes()
            info = zipfile.ZipInfo('Alpha_Anthology/' + name, (2026, 12, 2, 0, 0, 0))
            # Losslessly compress the large immutable disc cache and raw UI
            # rasters with LZMA so one master stays below the 512 MiB limit.
            # Payload bytes and their SHA-256 manifest remain unchanged.
            info.compress_type = (zipfile.ZIP_LZMA if name=='cache/anthology/X_DATA.BIN'
                                  or path.suffix.lower() in {'.rgba','.exe'} else zipfile.ZIP_DEFLATED)
            archive.writestr(info, data)
            manifest.append(dict(path=name, bytes=len(data), sha256=hashlib.sha256(data).hexdigest()))
        archive.writestr('Alpha_Anthology/CHECKPOINT_MANIFEST.json', json.dumps(manifest, indent=2) + '\n')
    with zipfile.ZipFile(temporary) as archive:
        bad = archive.testzip()
        if bad:
            raise ValueError('Checkpoint CRC verification failed: ' + bad)
    if temporary.stat().st_size>512*1024*1024:
        raise ValueError('Source checkpoint exceeds the 512 MiB transfer limit; retain the validated partial and improve lossless compression')
    temporary.replace(output)
    with output.open('rb') as f:
        digest = hashlib.file_digest(f, 'sha256').hexdigest()
    print(json.dumps(dict(path=str(output), bytes=output.stat().st_size,
                          sha256=digest, files=len(selected), playable_game_build=False), indent=2))


if __name__ == '__main__':
    main()
