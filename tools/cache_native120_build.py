#!/usr/bin/env python3
"""Save/restore the current Windows warm-cache delta over immutable Source119 anchors."""
import argparse,hashlib,io,json,tarfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def sha(p):
 with Path(p).open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()
def main():
 p=argparse.ArgumentParser();p.add_argument('action',choices=['save','restore']);a=p.parse_args();archive=ROOT/'cache/build/native120_windows.tar.xz';record=ROOT/'reference/native120_build_cache.json'
 if a.action=='restore':
  proof=json.loads(record.read_text());assert sha(archive)==proof['sha256']
  with tarfile.open(archive)as t:
   meta=json.load(t.extractfile('BUILD_CACHE.json'))
   for row in meta['anchors']:assert sha(ROOT/row['path'])==row['sha256']
   for row in meta['files']:
    rel=Path(row['path']);assert not rel.is_absolute()and'..'not in rel.parts
    b=t.extractfile(row['path']).read();assert len(b)==row['bytes']and hashlib.sha256(b).hexdigest()==row['sha256']
    target=ROOT/rel;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(b);target.chmod(row['mode'])
  print('Verified native120 Windows cache restored:',len(meta['files']));return
 anchors=[];baseline={}
 for name in ['collection_windows_aot.tar.xz','menu118_windows.tar.xz','dreamcast_windows_aot.tar.xz','regression119_windows.tar.xz']:
  path=ROOT/'cache/build'/name;anchors.append(dict(path=path.relative_to(ROOT).as_posix(),sha256=sha(path)))
  with tarfile.open(path)as t:
   for row in json.load(t.extractfile('BUILD_CACHE.json'))['files']:
    key=('build/collection_windows/'if name=='collection_windows_aot.tar.xz'else'')+row['path'];baseline[key]=row['sha256']
 files=[]
 for folder in ['collection_windows','publicity_windows','naomi_windows','dreamcast_windows','max_windows']:
  for f in sorted((ROOT/'build'/folder).rglob('*')):
   if f.is_file()and f.suffix in {'.o','.d','.sha256','.json','.exe','.a'}:
    n=f.relative_to(ROOT).as_posix();digest=sha(f)
    if baseline.get(n)!=digest:files.append(dict(path=n,bytes=f.stat().st_size,sha256=digest,mode=f.stat().st_mode&0o777))
 meta=dict(anchors=anchors,files=files,shipping=False,source_checkpoint=120)
 pending=archive.with_suffix('.partial')
 with tarfile.open(pending,'w:xz',preset=3,dereference=True)as t:
  data=(json.dumps(meta,indent=2)+'\n').encode();info=tarfile.TarInfo('BUILD_CACHE.json');info.size=len(data);t.addfile(info,io.BytesIO(data))
  for row in files:t.add(ROOT/row['path'],arcname=row['path'],recursive=False)
 with tarfile.open(pending)as t:
  for row in files:assert hashlib.sha256(t.extractfile(row['path']).read()).hexdigest()==row['sha256']
 pending.replace(archive);proof=dict(path=archive.relative_to(ROOT).as_posix(),bytes=archive.stat().st_size,sha256=sha(archive),files=len(files),anchors=anchors,all_payloads_verified=True,shipping=False);record.write_text(json.dumps(proof,indent=2)+'\n');print(json.dumps(proof,indent=2))
if __name__=='__main__':main()
