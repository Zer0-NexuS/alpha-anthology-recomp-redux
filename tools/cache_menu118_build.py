#!/usr/bin/env python3
"""Persist current NAOMI objects and a selector delta; Dreamcast has its own cache."""
import argparse,hashlib,io,json,tarfile
from pathlib import Path
from build_naomi_check import ROOT
def sha(p):
 with Path(p).open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('action',choices=['save','restore'],nargs='?',default='save');args=p.parse_args();archive=ROOT/'cache/build/menu118_windows.tar.xz';record=ROOT/'reference/menu118_build_cache.json'
 if args.action=='restore':
  r=json.loads(record.read_text());assert sha(archive)==r['sha256']
  with tarfile.open(archive)as t:
   rows=json.load(t.extractfile('BUILD_CACHE.json'))['files']
   for row in rows:
    path=Path(row['path']);assert not path.is_absolute()and'..'not in path.parts;data=t.extractfile(row['path']).read();assert len(data)==row['bytes']and hashlib.sha256(data).hexdigest()==row['sha256']
   for row in rows:
    f=ROOT/row['path'];f.parent.mkdir(parents=True,exist_ok=True);f.write_bytes(t.extractfile(row['path']).read());f.chmod(row['mode'])
  print('Verified menu118 Windows cache restored',len(rows));return
 proof=json.loads((ROOT/'evidence/naomi_windows_build.json').read_text());linked={r['path']:r['sha256']for r in proof['linked_objects']};files=set();digests={};count=0
 for idx in (ROOT/'build/naomi_windows/objects').glob('deps-*.json'):
  r=json.loads(idx.read_text());obj=idx.parent/r['object'];name=obj.relative_to(ROOT).as_posix()
  if name not in linked:continue
  assert sha(obj)==linked[name]==r['object_sha256']
  for d in r['dependencies']:
   if d not in digests:digests[d]=sha(d)
  assert hashlib.sha256(json.dumps([(d,digests[d])for d in r['dependencies']]).encode()).hexdigest()==r['signature'];files.update([idx,obj]);count+=1
 assert count==proof['translation_units'];exe=ROOT/'build/naomi_windows/AlphaNaomi.exe';assert sha(exe)==proof['sha256'];files.add(exe)
 anchor=ROOT/'cache/build/collection_windows_aot.tar.xz'
 with tarfile.open(anchor)as t:previous={r['path']:r['sha256']for r in json.load(t.extractfile('BUILD_CACHE.json'))['files']}
 for f in (ROOT/'build/collection_windows').iterdir():
  if f.is_file()and(f.suffix in('.o','.d','.sha256')or f.name=='AlphaAnthology.exe')and previous.get(f.name)!=sha(f):files.add(f)
 rows=[dict(path=f.relative_to(ROOT).as_posix(),sha256=sha(f),bytes=f.stat().st_size,mode=f.stat().st_mode&0o777)for f in sorted(files)];pending=archive.with_suffix('.partial')
 with tarfile.open(pending,'w:xz',preset=3)as t:
  b=(json.dumps(dict(files=rows,selector_anchor=anchor.relative_to(ROOT).as_posix(),selector_anchor_sha256=sha(anchor),shipping=False),indent=2)+'\n').encode();i=tarfile.TarInfo('BUILD_CACHE.json');i.size=len(b);t.addfile(i,io.BytesIO(b))
  for row in rows:t.add(ROOT/row['path'],arcname=row['path'],recursive=False)
 with tarfile.open(pending)as t:
  for row in rows:assert hashlib.sha256(t.extractfile(row['path']).read()).hexdigest()==row['sha256']
 pending.replace(archive);r=dict(path=archive.relative_to(ROOT).as_posix(),sha256=sha(archive),bytes=archive.stat().st_size,files=len(rows),naomi_source_units=count,all_payloads_verified=True,shipping=False);record.write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
if __name__=='__main__':main()
