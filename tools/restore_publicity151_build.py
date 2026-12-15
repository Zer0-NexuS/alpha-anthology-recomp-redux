"""Restore hash-verified CP Changer candidate and private before/after evidence."""
import hashlib
import json
import tarfile
from pathlib import Path
from cache_naomi121_build import ROOT, sha

row = json.loads((ROOT / 'reference/publicity151_build_cache.json').read_text())['archive']
archive = ROOT / row['path']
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
print('Verified CP Changer151 cache restored; builders must still validate current content.')
