#!/usr/bin/env python3
"""Keep checked Windows Saturn build products for recovery; never a release ZIP."""
import argparse
import hashlib
import io
import json
from pathlib import Path
import tarfile
import subprocess
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('action',choices=['save','restore']);p.add_argument('--work',type=Path,default=ROOT/'build/saturn_windows');p.add_argument('--archive',type=Path,default=ROOT/'cache/build/saturn_windows_aot.tar.xz');p.add_argument('--compiler',type=Path,help='Verify and rebase dependency stamps after restoring the Linux generated-source cache');a=p.parse_args()
    if a.action=='save':
        report=json.loads((ROOT/'evidence/saturn_windows_build.json').read_text());exe=a.work/'AlphaSaturn.exe'
        if sha(exe)!=report['sha256']:raise SystemExit('Verified Windows binary changed')
        active=set(json.loads((a.work/'BUILD_INPUTS.json').read_text())['objects'])
        def retained(p):
            if p.name in ['AlphaSaturn.exe','SDL3.dll','link.rsp','BUILD_INPUTS.json']:return True
            return p.suffix in ['.o','.sha256','.d'] and p.with_suffix('.o').relative_to(a.work).as_posix() in active
        selected=[p for p in sorted(a.work.rglob('*')) if p.is_file() and retained(p)]
        rows=[dict(path=p.relative_to(a.work).as_posix(),bytes=p.stat().st_size,sha256=sha(p)) for p in selected]
        manifest=dict(files=rows,build=report,source_root=str(ROOT),builder_sha256=sha(ROOT/'tools/build_saturn_windows.py'),shipping=False,compiler_inputs_revalidated_by_builder=True)
        pending=a.archive.with_suffix('.partial');a.archive.parent.mkdir(parents=True,exist_ok=True)
        with tarfile.open(pending,'w:xz' if a.archive.suffix=='.xz' else 'w:gz',**({'preset':3} if a.archive.suffix=='.xz' else {'compresslevel':6})) as tar:
            data=(json.dumps(manifest,indent=2)+'\n').encode();member=tarfile.TarInfo('BUILD_CACHE.json');member.size=len(data);tar.addfile(member,io.BytesIO(data))
            for row in rows:tar.add(a.work/row['path'],arcname=row['path'],recursive=False)
        with tarfile.open(pending,'r:*') as tar:
            for row in rows:
                data=tar.extractfile(row['path']).read()
                if len(data)!=row['bytes'] or hashlib.sha256(data).hexdigest()!=row['sha256']:raise SystemExit('Windows build cache verification failed')
        pending.replace(a.archive);result=dict(path=str(a.archive),bytes=a.archive.stat().st_size,sha256=sha(a.archive),files=len(rows),payloads_verified=True,shipping=False)
        (ROOT/'evidence/saturn_windows_cache.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2));return
    with tarfile.open(a.archive,'r:*') as tar:
        manifest=json.load(tar.extractfile('BUILD_CACHE.json'));expected={'BUILD_CACHE.json',*(r['path'] for r in manifest['files'])}
        if len(tar.getmembers())!=len(expected) or set(tar.getnames())!=expected:raise SystemExit('Unexpected Windows cache members')
        for row in manifest['files']:
            relative=Path(row['path']);member=tar.getmember(row['path'])
            if relative.is_absolute() or '..' in relative.parts or not member.isfile():raise SystemExit('Unsafe Windows cache member')
            data=tar.extractfile(member).read()
            if len(data)!=row['bytes'] or hashlib.sha256(data).hexdigest()!=row['sha256']:raise SystemExit('Windows cache payload changed')
            target=a.work/relative;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
    rebased=0
    if a.compiler:
        inputs=json.loads((a.work/'BUILD_INPUTS.json').read_text());version=subprocess.check_output([str(a.compiler),'--version'],text=True)
        if version!=inputs['compiler_version']:raise SystemExit('Windows compiler identity changed; rebuild objects instead of rebasing')
        old_root=inputs['source_root']
        for relative,row in inputs['objects'].items():
            flags=[f.replace(old_root,str(ROOT)) for f in row['flags']]
            files=[dict(path=r['path'].replace(old_root,str(ROOT)),sha256=r['sha256']) for r in row['inputs']]
            if not all(Path(r['path']).is_file() and sha(Path(r['path']))==r['sha256'] for r in files):continue
            h=hashlib.sha256((version+str(flags)).encode())
            for r in sorted(files,key=lambda r:r['path']):h.update(r['path'].encode());h.update(bytes.fromhex(r['sha256']))
            obj=a.work/relative;dep=obj.with_suffix('.d');stamp=obj.with_suffix('.sha256')
            if dep.exists():dep.write_text(dep.read_text().replace(old_root,str(ROOT)))
            stamp.write_text('deps-v2:'+h.hexdigest());row['flags']=flags;row['inputs']=files;rebased+=1
        inputs['source_root']=str(ROOT);(a.work/'BUILD_INPUTS.json').write_text(json.dumps(inputs,indent=2)+'\n')
    print(json.dumps(dict(restored=True,files=len(manifest['files']),verified_rebased_objects=rebased,compiler_inputs_must_be_revalidated=True)))
if __name__=='__main__':main()
