"""Preserve the guarded Saturn candidate and ordered registration evidence."""
import argparse
import hashlib
import json
import tarfile
from pathlib import Path
from cache_naomi121_build import ROOT, sha, write_cache
from build_cache_guard import verify_link


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=['save', 'restore'])
    args = parser.parse_args()
    archive = ROOT / 'cache/build/saturn150_build.tar.xz'
    record = ROOT / 'reference/saturn150_build_cache.json'
    if args.action == 'restore':
        row = json.loads(record.read_text())['archive']
        assert sha(archive) == row['sha256']
        with tarfile.open(archive) as cache:
            manifest = json.load(cache.extractfile('BUILD_CACHE.json'))
            for anchor in manifest['anchors']:
                assert sha(ROOT / anchor['path']) == anchor['sha256']
            for row in manifest['files']:
                rel = Path(row['path']); assert not rel.is_absolute() and '..' not in rel.parts
                data = cache.extractfile(row['path']).read()
                assert len(data) == row['bytes'] and hashlib.sha256(data).hexdigest() == row['sha256']
                dest = ROOT / rel; dest.parent.mkdir(parents=True, exist_ok=True)
                if dest.is_symlink(): dest.unlink()
                dest.write_bytes(data); dest.chmod(row['mode'])
        print('Saturn150 payloads restored; builders must still validate current input content.')
        return
    assert not archive.exists() and not record.exists()
    verify_link(ROOT / 'build/saturn_windows/AlphaSaturn.exe')
    parent = ROOT / 'cache/build/saturn131_build.tar.xz'
    baseline = {}
    with tarfile.open(parent) as cache:
        for row in json.load(cache.extractfile('BUILD_CACHE.json'))['files']:
            baseline[row['path']] = row['sha256']
    files = [p for p in sorted((ROOT / 'build/saturn_windows').rglob('*'))
             if p.is_file() and p.suffix in {'.o', '.d', '.sha256', '.json', '.exe', '.dll'}
             and baseline.get(p.relative_to(ROOT).as_posix()) != sha(p)]
    files.extend([ROOT / 'build/saturn_gpu_stream_mednafen_gpu/stream-check_registration150',
                  ROOT / 'build/saturn150-live-frame-replay', ROOT / 'build/saturn150-windows.log',
                  ROOT / 'build/saturn150/composition_kernel.inc'])
    files.extend(p for p in sorted((ROOT / 'build/saturn150/ordered').iterdir()) if p.is_file())
    files.extend(p for p in sorted((ROOT / 'build/saturn150/source-before').iterdir()) if p.is_file())
    row = write_cache(archive.name, files,
                      dict(anchors=[dict(path=parent.relative_to(ROOT).as_posix(), sha256=sha(parent))],
                           platform='Windows x64 Saturn20 candidate; private ordered graphics evidence',
                           content_bound_objects_and_link=True, windows_runtime_execution=False), checkpoint=150)
    record.write_text(json.dumps(dict(source_checkpoint=150, shipping=False, archive=row), indent=2) + '\n')
    print(json.dumps(row, indent=2))


if __name__ == '__main__':
    main()
