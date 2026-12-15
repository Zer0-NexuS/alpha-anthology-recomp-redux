"""Preserve the three newly labelled Patch20 Windows test players."""
import argparse, hashlib, json, tarfile
from pathlib import Path
from cache_naomi121_build import ROOT, sha, write_cache
from cache_beta134_build import metadata
from build_cache_guard import verify_link


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=['save', 'restore'])
    args = parser.parse_args()
    record = ROOT / 'reference/test149_build_cache.json'
    archive = ROOT / 'cache/build/test149_build.tar.xz'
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
                target = ROOT / rel; target.parent.mkdir(parents=True, exist_ok=True)
                if target.is_symlink(): target.unlink()
                target.write_bytes(data); target.chmod(row['mode'])
        print('Verified Patch20 test build cache restored; revalidate current inputs.')
        return
    assert not archive.exists() and not record.exists()
    proof = json.loads((ROOT / 'evidence/test20/Windows_Build_Verification.json').read_text())
    for name, folder in [('AlphaAnthology.exe', 'collection_windows'), ('AlphaMax.exe', 'max_windows'), ('AlphaPublicity.exe', 'publicity_windows')]:
        path = ROOT / 'build' / folder / name
        verify_link(path); assert sha(path) == proof['players'][name]['sha256']
    parent = ROOT / 'cache/build/max148_build.tar.xz'
    anchors = metadata(parent)['anchors'] + [dict(path=parent.relative_to(ROOT).as_posix(), sha256=sha(parent))]
    baseline = {}
    for anchor in anchors:
        path = ROOT / anchor['path']; assert sha(path) == anchor['sha256']
        for row in metadata(path)['files']:
            prefix = 'build/collection_windows/' if path.name == 'collection_windows_aot.tar.xz' else ''
            baseline[prefix + row['path']] = row['sha256']
    files = []
    for folder in ['collection_windows', 'max_windows', 'publicity_windows']:
        for path in sorted((ROOT / 'build' / folder).glob('*')):
            if path.is_file() and path.suffix in {'.o', '.d', '.sha256', '.json', '.exe'} and baseline.get(path.relative_to(ROOT).as_posix()) != sha(path):
                files.append(path)
    files.extend(sorted((ROOT / 'build').glob('test20-*.log')))
    row = write_cache(archive.name, files, dict(anchors=anchors, platform='Windows x64 Patch20 test: selector, MAX, CP Changer',
                      content_bound_objects_and_links=True, unrelated_players_retained_from_patch19=True,
                      windows_runtime_execution=False), checkpoint=149)
    record.write_text(json.dumps(dict(source_checkpoint=149, shipping=False, archive=row), indent=2) + '\n')
    print(json.dumps(row, indent=2))


if __name__ == '__main__':
    main()
