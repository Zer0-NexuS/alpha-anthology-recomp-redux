"""Complete immutable source/cache delta over the verified Source124 revision0."""
import argparse
import hashlib
import json
import zipfile
from pathlib import Path
from pack_source import ROOT, include


def sha(p):
    with p.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--parent', type=Path, required=True)
    a = p.parse_args()
    assert sha(a.parent) == 'c6bfcb10ec96579dd31bb0f8223c7e18d9ed170e1b60244a1099caf3998b851d'
    with zipfile.ZipFile(a.parent) as z:
        previous = {r['path']: r for r in json.loads(z.read('Alpha_Anthology/CHECKPOINT_MANIFEST.json'))}
    selected = {f.relative_to(ROOT).as_posix(): f for f in sorted(ROOT.rglob('*')) if f.is_file() and include(f)}
    rows = [dict(path=n, bytes=f.stat().st_size, sha256=sha(f)) for n, f in sorted(selected.items())]
    changed = [r for r in rows if previous.get(r['path'], {}).get('sha256') != r['sha256']]
    deleted = sorted(previous.keys() - selected.keys())
    assert not deleted
    metadata = dict(checkpoint=125, working_not_release=True,
                    parent_library_file_id='private backup reference', parent_version=0,
                    parent_sha256=sha(a.parent), changed_files=len(changed), deleted_paths=deleted,
                    current_status='docs/PATCH18_CHECKPOINT_125.md', max_corner_motion_locally_verified=True,
                    owner_patch17_fps_accepted=True, target_hz=59.637405,
                    guarded_builds=True, windows_execution_of_patch18_measured=False,
                    next_tasks=['Saturn16:9 background zoom/distortion', 'CP Changer16:9 backgrounds and outboard super meters'])
    output = ROOT.parent / 'Alpha_Anthology_Source_Cache_125_Working.zip'
    if output.exists():
        raise ValueError('Immutable checkpoint already exists; never overwrite a saved revision')
    pending = output.with_suffix('.partial.zip')
    with zipfile.ZipFile(pending, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for r in changed:
            z.write(selected[r['path']], 'Alpha_Anthology/' + r['path'])
        z.writestr('Alpha_Anthology/CHECKPOINT_MANIFEST.json', json.dumps(rows, indent=2) + '\n')
        z.writestr('Alpha_Anthology/CHECKPOINT_125.json', json.dumps(metadata, indent=2) + '\n')
    with zipfile.ZipFile(pending) as z:
        assert z.testzip() is None
        for r in changed:
            data = z.read('Alpha_Anthology/' + r['path'])
            assert len(data) == r['bytes'] and hashlib.sha256(data).hexdigest() == r['sha256']
    union = dict(previous)
    union.update({r['path']: r for r in changed})
    assert union == {r['path']: r for r in rows}
    pending.replace(output)
    print(json.dumps(dict(path=str(output), bytes=output.stat().st_size, sha256=sha(output),
                          source_files=len(rows), restored_union_verified=True, **metadata), indent=2))


if __name__ == '__main__':
    main()
