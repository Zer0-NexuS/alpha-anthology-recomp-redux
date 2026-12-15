#!/usr/bin/env python3
"""Retain only verified, currently linked Dreamcast Windows objects and evidence."""
import argparse,hashlib,io,json,tarfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def sha(p):
 with p.open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('action',choices=['save','restore'],nargs='?',default='save');a=p.parse_args()
 archive=ROOT/'cache/build/dreamcast_windows_aot.tar.xz';record=ROOT/'reference/dreamcast_build_cache.json'
 if a.action=='restore':
  r=json.loads(record.read_text());assert sha(archive)==r['sha256']
  with tarfile.open(archive)as t:
   rows=json.load(t.extractfile('BUILD_CACHE.json'))['files']
   for row in rows:
    name=Path(row['path']);assert not name.is_absolute()and'..'not in name.parts
    data=t.extractfile(row['path']).read();assert len(data)==row['bytes']and hashlib.sha256(data).hexdigest()==row['sha256']
   for row in rows:
    out=ROOT/row['path'];out.parent.mkdir(parents=True,exist_ok=True);out.write_bytes(t.extractfile(row['path']).read());out.chmod(row['mode'])
  print('Verified Dreamcast warm-cache files restored:',len(rows));return
 proof=json.loads((ROOT/'evidence/dreamcast_windows_build.json').read_text());files=set();linked={r['path']:r['sha256']for r in proof['linked_objects']};count=0;digests={}
 for index in [*(ROOT/'build/dreamcast_windows/objects').glob('deps-*.json'),*(ROOT/'build/dreamcast_windows/ending_objects').glob('deps-*.json')]:
  r=json.loads(index.read_text());obj=index.parent/r['object'];rel=obj.relative_to(ROOT).as_posix()
  if rel not in linked:continue
  assert sha(obj)==linked[rel]==r['object_sha256']
  for dep in r['dependencies']:
   if dep not in digests:digests[dep]=sha(Path(dep))
  signature=hashlib.sha256(json.dumps([(d,digests[d])for d in r['dependencies']]).encode()).hexdigest();assert signature==r['signature']
  files.update([index,obj]);count+=1
 assert count==proof['translation_units']
 for rel,digest in linked.items():
  f=ROOT/rel;assert sha(f)==digest;files.add(f)
  if f.parent.name=='chd':files.add(f.with_suffix('.sha256'))
 files.add(ROOT/'build/dreamcast_windows/AlphaDreamcast.exe');assert sha(ROOT/'build/dreamcast_windows/AlphaDreamcast.exe')==proof['sha256']
 files.add(ROOT/'build/collection_windows/AlphaAnthology.exe')
 rows=[dict(path=f.relative_to(ROOT).as_posix(),bytes=f.stat().st_size,sha256=sha(f),mode=f.stat().st_mode&0o777)for f in sorted(files)]
 pending=archive.with_suffix('.partial');archive.parent.mkdir(parents=True,exist_ok=True)
 with tarfile.open(pending,'w:xz',preset=3,dereference=True)as t:
  data=(json.dumps(dict(files=rows,shipping=False),indent=2)+'\n').encode();info=tarfile.TarInfo('BUILD_CACHE.json');info.size=len(data);t.addfile(info,io.BytesIO(data))
  for row in rows:t.add(ROOT/row['path'],arcname=row['path'],recursive=False)
 with tarfile.open(pending)as t:
  for row in rows:assert hashlib.sha256(t.extractfile(row['path']).read()).hexdigest()==row['sha256']
 pending.replace(archive);r=dict(path=archive.relative_to(ROOT).as_posix(),bytes=archive.stat().st_size,sha256=sha(archive),source_units=count,files=len(rows),all_payloads_verified=True,shipping=False)
 record.write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
if __name__=='__main__':main()
