"""Load one immutable Anthology module, rebuilding its checked cache if absent."""
import hashlib
import json
from pathlib import Path
from audit_anthology import mwo3_decode

ROOT=Path(__file__).resolve().parents[1]


def load_module(index,cache_directory=None):
    records=json.loads((ROOT/'evidence/anthology_afs_manifest.json').read_text())
    record=next(r for r in records if r['index']==index)
    if 'decoded_sha256' not in record:
        raise ValueError(f'AFS entry {index} is not a verified module')
    directory=Path(cache_directory) if cache_directory is not None else ROOT/'cache/anthology/modules'
    path=directory/f'X_{index:04d}.dec'
    if path.exists():
        data=path.read_bytes()
    else:
        with (ROOT/'cache/anthology/X_DATA.BIN').open('rb') as source:
            source.seek(record['offset']);encoded=source.read(record['size'])
        if len(encoded)!=record['size'] or hashlib.sha256(encoded).hexdigest()!=record['sha256']:
            raise ValueError(f'Original encoded module {index} changed')
        data=mwo3_decode(encoded)
        if len(data)!=record['decoded_bytes'] or hashlib.sha256(data).hexdigest()!=record['decoded_sha256']:
            raise ValueError(f'Decoded module {index} differs from the verified source')
        directory.mkdir(parents=True,exist_ok=True);path.write_bytes(data)
    if len(data)!=record['decoded_bytes'] or hashlib.sha256(data).hexdigest()!=record['decoded_sha256']:
        raise ValueError(f'Existing cached module {index} changed')
    return path,data
