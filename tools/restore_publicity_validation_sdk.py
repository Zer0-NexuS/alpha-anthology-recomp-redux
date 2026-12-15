#!/usr/bin/env python3
"""Restore the full pinned private SDL GPU library; the old link stub is not a runtime."""
import hashlib,json,tarfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
meta=json.loads((ROOT/'reference/publicity_validation_sdk.json').read_text());archive=ROOT/meta['archive']
assert hashlib.sha256(archive.read_bytes()).hexdigest()==meta['sha256']
with tarfile.open(archive)as t:
 matches=[m for m in t.getmembers()if m.isfile()and Path(m.name).name=='libSDL3.so.0'];assert len(matches)==1
 b=t.extractfile(matches[0]).read();assert hashlib.sha256(b).hexdigest()==meta['library_sha256']
 folder=Path('/tmp/alpha-publicity-validation');folder.mkdir(parents=True,exist_ok=True);(folder/'libSDL3.so.0').write_bytes(b)
print('Verified full private SDL GPU runtime restored.')
