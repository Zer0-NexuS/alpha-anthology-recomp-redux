"""Preserve the MAX147 candidate and its bounded four-stage evidence."""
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
    record = ROOT / 'reference/max147_build_cache.json'
    archive = ROOT / 'cache/build/max147_build.tar.xz'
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
        print('Verified MAX147 cache restored; builders must revalidate current inputs.')
        return
    assert not archive.exists() and not record.exists(), 'Immutable checkpoint already exists'
    from build_cache_guard import verify_link
    for name in ['build/max_windows/AlphaMax.exe', 'build/max_native/max_boot',
                 'build/psp_windows_sdk/libpsprecomp.a']:
        verify_link(ROOT / name)
    proof = json.loads((ROOT / 'evidence/max_reference147/Windows_Build_Verification.json').read_text())
    assert proof['passed'] and proof['protected_accepted_source_files'] == 328
    for row in proof['source_bindings']:
        assert sha(ROOT / row['path']) == row['sha256']
    parent = ROOT / 'cache/build/hyper_reference146_build.tar.xz'
    anchors = metadata(parent)['anchors'] + [dict(path=parent.relative_to(ROOT).as_posix(), sha256=sha(parent))]
    baseline = {}
    for anchor in anchors:
        path = ROOT / anchor['path']
        assert sha(path) == anchor['sha256']
        for row in metadata(path)['files']:
            prefix = 'build/collection_windows/' if path.name == 'collection_windows_aot.tar.xz' else ''
            baseline[prefix + row['path']] = row['sha256']
    files = []
    for folder in ['build/max_native', 'build/max_windows', 'build/psp_wide_reference_sdk']:
        for path in sorted((ROOT / folder).glob('*')):
            # These three orphaned probe objects belong to the rejected
            # object/link stem collision, not to the current checked link.
            if folder == 'build/max_native' and path.name in {'max_boot.o', 'max_boot.d', 'max_boot.sha256'}:
                continue
            if path.is_file() and baseline.get(path.relative_to(ROOT).as_posix()) != sha(path):
                files.append(path)
    for folder in ['build/max_reference147', 'build/max_reference147/final',
                   'build/max_reference147/final-evidence']:
        files.extend(path for path in sorted((ROOT / folder).rglob('*')) if path.is_file())
    files.extend(path for path in sorted((ROOT / 'build').glob('max*147*.log')) if path.is_file())
    # Stable paths for original-frame parity and pixel-command provenance.
    for path in sorted((ROOT / 'build/max_reference147/original-regressions').rglob('*')):
        if path.is_file():
            files.append(path)
    files = sorted({path.relative_to(ROOT).as_posix(): path for path in files}.values())
    row = write_cache(archive.name, files, dict(anchors=anchors,
                      platform='Windows x64 MAX candidate and private native raster diagnostics',
                      content_bound_objects_and_link=True, complete_38_stage_sweep_pending=True,
                      accepted_MAX18_protected_sources=328, windows_runtime_fps_claim=False), checkpoint=147)
    record.write_text(json.dumps(dict(source_checkpoint=147, shipping=False, archive=row), indent=2) + '\n')
    print(json.dumps(row, indent=2))


if __name__ == '__main__':
    main()
