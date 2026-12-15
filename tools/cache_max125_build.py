"""Immutable guarded Windows-build and motion-probe delta above Source124."""
import argparse
import json
from pathlib import Path
import tarfile
from cache_naomi121_build import ROOT, sha, write_cache


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('action', choices=['save', 'restore'])
    a = p.parse_args()
    record = ROOT / 'reference/max125_build_cache.json'
    archive = ROOT / 'cache/build/max125_build.tar.xz'
    if a.action == 'restore':
        r = json.loads(record.read_text())['archive']
        assert sha(archive) == r['sha256']
        with tarfile.open(archive) as t:
            meta = json.load(t.extractfile('BUILD_CACHE.json'))
            for anchor in meta['anchors']:
                assert sha(ROOT / anchor['path']) == anchor['sha256']
            for row in meta['files']:
                rel = Path(row['path'])
                assert not rel.is_absolute() and '..' not in rel.parts
                data = t.extractfile(row['path']).read()
                import hashlib
                assert len(data) == row['bytes'] and hashlib.sha256(data).hexdigest() == row['sha256']
                target = ROOT / rel
                target.parent.mkdir(parents=True, exist_ok=True)
                if target.is_symlink():
                    target.unlink()
                target.write_bytes(data)
                target.chmod(row['mode'])
        print('Verified Source125 guarded build cache restored; builders still validate current inputs.')
        return
    if archive.exists() or record.exists():
        raise ValueError('Source125 cache is immutable; use a new checkpoint for later work')
    baseline, anchors = {}, []
    names = ['collection_windows_aot.tar.xz', 'menu118_windows.tar.xz', 'dreamcast_windows_aot.tar.xz',
             'regression119_windows.tar.xz', 'native120_windows.tar.xz', 'native121_windows.tar.xz',
             'native122_windows.tar.xz', 'publicity123_build.tar.xz', 'max124_build.tar.xz']
    for name in names:
        f = ROOT / 'cache/build' / name
        anchors.append(dict(path=f.relative_to(ROOT).as_posix(), sha256=sha(f)))
        with tarfile.open(f) as t:
            for row in json.load(t.extractfile('BUILD_CACHE.json'))['files']:
                path = ('build/collection_windows/' if name == 'collection_windows_aot.tar.xz' else '') + row['path']
                baseline[path] = row['sha256']
    files = []
    for folder in ['build/collection_windows', 'build/max_windows', 'build/psp_windows_sdk']:
        files.extend(f for f in sorted((ROOT / folder).glob('*')) if f.is_file()
                     and f.suffix in {'.o', '.d', '.sha256', '.json', '.exe', '.a'}
                     and baseline.get(f.relative_to(ROOT).as_posix()) != sha(f))
    files.extend(ROOT / 'build/max18' / n for n in ['max_boot_before', 'max_boot_after', 'view-shift', 'stage-envelopes'])
    r = write_cache(archive.name, files, dict(anchors=anchors, platform='Windows x64 MAX18/selector18; private native motion probes',
                                            content_bound_object_and_link_receipts=True,
                                            timestamp_reuse=False, windows_execution_verified=False), checkpoint=125)
    record.write_text(json.dumps(dict(source_checkpoint=125, shipping=False, archive=r), indent=2) + '\n')
    print(json.dumps(r, indent=2))


if __name__ == '__main__':
    main()
