"""Preserve the completed MAX stage/meter audit above immutable147."""
import argparse
import hashlib
import json
from pathlib import Path
import tarfile
from cache_naomi121_build import ROOT, sha, write_cache
from cache_beta134_build import metadata


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=['save', 'restore'])
    args = parser.parse_args()
    record = ROOT / 'reference/max148_build_cache.json'
    archive = ROOT / 'cache/build/max148_build.tar.xz'
    if args.action == 'restore':
        row = json.loads(record.read_text())['archive']
        assert sha(archive) == row['sha256']
        with tarfile.open(archive) as cache:
            manifest = json.load(cache.extractfile('BUILD_CACHE.json'))
            for anchor in manifest['anchors']:
                assert sha(ROOT / anchor['path']) == anchor['sha256']
            for row in manifest['files']:
                rel = Path(row['path'])
                assert not rel.is_absolute() and '..' not in rel.parts
                data = cache.extractfile(row['path']).read()
                assert len(data) == row['bytes'] and hashlib.sha256(data).hexdigest() == row['sha256']
                target = ROOT / rel
                target.parent.mkdir(parents=True, exist_ok=True)
                if target.is_symlink():
                    target.unlink()
                target.write_bytes(data)
                target.chmod(row['mode'])
        print('Verified MAX148 diagnostics restored; player candidates remain147/144.')
        return
    assert not archive.exists() and not record.exists()
    from build_cache_guard import verify_link
    for name in ['build/max_windows/AlphaMax.exe', 'build/max_native/max_boot',
                 'build/psp_windows_sdk/libpsprecomp.a']:
        verify_link(ROOT / name)
    corners = json.loads((ROOT / 'evidence/max_reference148/Corner_Bindings.json').read_text())
    review = json.loads((ROOT / 'evidence/max_reference148/Personal_Inspection.json').read_text())
    meters = json.loads((ROOT / 'evidence/max_reference148/ISM_Corner_Bindings.json').read_text())
    assert corners['native_routes_completed'] == 38
    assert review['personally_reviewed_choices'] == list(range(1, 39))
    assert review['reviewed_images'] == 76
    assert meters['personally_reviewed'] and len(meters['frames']) == 6
    parent = ROOT / 'cache/build/max147_build.tar.xz'
    anchors = metadata(parent)['anchors'] + [dict(path=parent.relative_to(ROOT).as_posix(), sha256=sha(parent))]
    for anchor in anchors:
        assert sha(ROOT / anchor['path']) == anchor['sha256']
    files = []
    for folder in ['build/max_reference148/remaining-tour', 'build/max_reference148/remaining-evidence',
                   'build/max_reference148/isms', 'build/max_reference148/selection-probe',
                   'build/max_reference147/remaining-review']:
        files.extend(path for path in sorted((ROOT / folder).rglob('*')) if path.is_file())
    row = write_cache(archive.name, files, dict(anchors=anchors,
                      platform='Private MAX native stage/meter diagnostics; unchanged147 Windows candidate',
                      selectable_stages=38, personally_reviewed_endpoint_images=76,
                      native_ISM_endpoint_images=6, windows_runtime_fps_claim=False), checkpoint=148)
    record.write_text(json.dumps(dict(source_checkpoint=148, shipping=False, archive=row), indent=2) + '\n')
    print(json.dumps(row, indent=2))


if __name__ == '__main__':
    main()
