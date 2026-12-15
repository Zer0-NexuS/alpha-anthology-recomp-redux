#!/usr/bin/env python3
"""Retain verified current NAOMI build objects and private replay helpers."""
import argparse,hashlib,io,json,tarfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
ARCHIVE=ROOT/'cache/build/beta07_naomi_native.tar.xz'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    p=argparse.ArgumentParser();p.add_argument('action',choices=['save','restore']);a=p.parse_args()
    if a.action=='restore':
        with tarfile.open(ARCHIVE)as tar:
            manifest=json.load(tar.extractfile('BUILD_CACHE.json'))
            for r in manifest['files']:
                path=Path(r['path'])
                if path.is_absolute()or'..'in path.parts:raise ValueError('Unsafe cache path')
                data=tar.extractfile(r['path']).read();assert len(data)==r['bytes']and hashlib.sha256(data).hexdigest()==r['sha256'];out=ROOT/path;out.parent.mkdir(parents=True,exist_ok=True);out.write_bytes(data);out.chmod(r['mode'])
        print('Verified NAOMI developer files restored:',len(manifest['files']));return
    files=set();digests={}
    for directory in ['naomi_windows/objects','naomi_native_services/objects','naomi_session_replay/objects']:
        for index in (ROOT/'build'/directory).glob('deps-*.json'):
            row=json.loads(index.read_text());deps=row['dependencies']
            if not all(Path(x).is_file()for x in deps):continue
            for x in deps:
                if x not in digests:digests[x]=sha(Path(x))
            if hashlib.sha256(json.dumps([(x,digests[x])for x in deps]).encode()).hexdigest()!=row['signature']:continue
            obj=index.parent/row['object']
            if not obj.is_file()or sha(obj)!=row['object_sha256']:continue
            files.update([index,obj])
    for name in ['naomi_session_replay/session-replay','naomi_recovery/draw.spv','naomi_recovery/encode.spv','naomi_recovery/draw.asm','naomi_recovery/encode.asm']:
        files.add(ROOT/'build'/name)
    rows=[dict(path=str(x.relative_to(ROOT)),bytes=x.stat().st_size,sha256=sha(x),mode=x.stat().st_mode&0o777)for x in sorted(files)];pending=ARCHIVE.with_suffix('.partial')
    with tarfile.open(pending,'w:xz',preset=3)as tar:
        data=(json.dumps(dict(files=rows,shipping=False,private_developer_cache=True),indent=2)+'\n').encode();m=tarfile.TarInfo('BUILD_CACHE.json');m.size=len(data);tar.addfile(m,io.BytesIO(data))
        for r in rows:tar.add(ROOT/r['path'],arcname=r['path'],recursive=False)
    with tarfile.open(pending)as tar:
        for r in rows:assert hashlib.sha256(tar.extractfile(r['path']).read()).hexdigest()==r['sha256']
    pending.replace(ARCHIVE);report=dict(path=str(ARCHIVE.relative_to(ROOT)),bytes=ARCHIVE.stat().st_size,sha256=sha(ARCHIVE),files=len(rows),all_payloads_verified=True,shipping=False)
    (ROOT/'reference/beta07_naomi_build_cache.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
