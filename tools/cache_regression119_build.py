#!/usr/bin/env python3
"""Save only new linked Windows objects over existing verified warm caches."""
import argparse,hashlib,io,json,tarfile
from pathlib import Path
from build_naomi_check import ROOT
def sha(p):
    with Path(p).open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('action',choices=['save','restore'],default='save',nargs='?');a=p.parse_args()
    archive=ROOT/'cache/build/regression119_windows.tar.xz';record=ROOT/'reference/regression119_build_cache.json'
    if a.action=='restore':
        r=json.loads(record.read_text());assert sha(archive)==r['sha256']
        with tarfile.open(archive)as t:
            metadata=json.load(t.extractfile('BUILD_CACHE.json'))
            for anchor in metadata['anchors']:assert sha(ROOT/anchor['path'])==anchor['sha256']
            for row in metadata['files']:
                name=Path(row['path']);assert not name.is_absolute()and'..'not in name.parts
                data=t.extractfile(row['path']).read();assert len(data)==row['bytes']and hashlib.sha256(data).hexdigest()==row['sha256']
            for row in metadata['files']:
                target=ROOT/row['path'];target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(t.extractfile(row['path']).read());target.chmod(row['mode'])
        print('Verified regression119 cache restored:',len(metadata['files']));return
    anchored={};anchors=[]
    for name in ['collection_windows_aot.tar.xz','menu118_windows.tar.xz','dreamcast_windows_aot.tar.xz']:
        path=ROOT/'cache/build'/name;anchors.append(dict(path=path.relative_to(ROOT).as_posix(),sha256=sha(path)))
        with tarfile.open(path)as t:
            rows=json.load(t.extractfile('BUILD_CACHE.json'))['files']
            for row in rows:
                n=row['path']
                if name=='collection_windows_aot.tar.xz':n='build/collection_windows/'+n
                anchored[n]=row['sha256']
    files=set();proof=json.loads((ROOT/'evidence/naomi_windows_build.json').read_text());linked={r['path']:r['sha256']for r in proof['linked_objects']};found=set();digests={}
    for idx in (ROOT/'build/naomi_windows/objects').glob('deps-*.json'):
        r=json.loads(idx.read_text());obj=idx.parent/r['object'];name=obj.relative_to(ROOT).as_posix()
        if name not in linked:continue
        assert sha(obj)==linked[name]==r['object_sha256'];found.add(name)
        for d in r['dependencies']:
            if d not in digests:digests[d]=sha(d)
        assert hashlib.sha256(json.dumps([(d,digests[d])for d in r['dependencies']]).encode()).hexdigest()==r['signature'];files.update([idx,obj])
    assert found==set(linked)
    exe=ROOT/'build/naomi_windows/AlphaNaomi.exe';assert sha(exe)==proof['sha256'];files.add(exe)
    for folder in ['max_windows','collection_windows']:
        for f in (ROOT/'build'/folder).iterdir():
            if f.is_file()and f.suffix in ['.o','.d','.sha256','.exe']:files.add(f)
    files.add(ROOT/'build/psp_windows_sdk/libpsprecomp.a')
    files={f for f in files if anchored.get(f.relative_to(ROOT).as_posix())!=sha(f)}
    rows=[dict(path=f.relative_to(ROOT).as_posix(),bytes=f.stat().st_size,sha256=sha(f),mode=f.stat().st_mode&0o777)for f in sorted(files)]
    pending=archive.with_suffix('.partial')
    with tarfile.open(pending,'w:xz',preset=3)as t:
        data=(json.dumps(dict(anchors=anchors,files=rows,shipping=False),indent=2)+'\n').encode();info=tarfile.TarInfo('BUILD_CACHE.json');info.size=len(data);t.addfile(info,io.BytesIO(data))
        for row in rows:t.add(ROOT/row['path'],arcname=row['path'],recursive=False)
    with tarfile.open(pending)as t:
        for row in rows:assert hashlib.sha256(t.extractfile(row['path']).read()).hexdigest()==row['sha256']
    pending.replace(archive);r=dict(path=archive.relative_to(ROOT).as_posix(),bytes=archive.stat().st_size,sha256=sha(archive),files=len(rows),naomi_units=proof['translation_units'],anchors=anchors,all_payloads_verified=True,shipping=False)
    record.write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
if __name__=='__main__':main()
