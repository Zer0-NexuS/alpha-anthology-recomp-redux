#!/usr/bin/env python3
"""Retain the cumulative Patch09 warm build delta over frozen Patch07."""
import argparse,hashlib,io,json,tarfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('action',choices=['save','restore'],nargs='?',default='save');args=parser.parse_args()
 anchor=ROOT/'cache/build/beta07_naomi_native.tar.xz'
 if args.action=='restore':
  archive=ROOT/'cache/build/beta09_naomi_delta.tar.xz';record=json.loads((ROOT/'reference/beta09_naomi_build_cache.json').read_text())
  if sha(archive)!=record['sha256']or sha(anchor)!=record['anchor_sha256']:raise ValueError('Warm-cache archive or anchor differs')
  with tarfile.open(archive)as t:
   rows=json.load(t.extractfile('BUILD_CACHE.json'))['files']
   for row in rows:
    name=Path(row['path'])
    if name.is_absolute()or'..'in name.parts:raise ValueError('Unsafe warm-cache path')
    data=t.extractfile(row['path']).read()
    if len(data)!=row['bytes']or hashlib.sha256(data).hexdigest()!=row['sha256']:raise ValueError('Warm-cache payload differs')
   for row in rows:
    path=ROOT/row['path'];path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(t.extractfile(row['path']).read());path.chmod(row['mode'])
  print('Verified Patch 09 warm-cache files restored:',len(rows));return
 with tarfile.open(anchor)as t:previous={r['path']:r for r in json.load(t.extractfile('BUILD_CACHE.json'))['files']}
 files=set();digests={}
 for directory in ['naomi_windows/objects','naomi_native_services/objects','naomi_session_replay/objects','naomi_perf/objects']:
  for index in (ROOT/'build'/directory).glob('deps-*.json'):
   row=json.loads(index.read_text());deps=row['dependencies']
   if not all(Path(x).is_file()for x in deps):continue
   for x in deps:
    if x not in digests:digests[x]=sha(Path(x))
   signature=hashlib.sha256(json.dumps([(x,digests[x])for x in deps]).encode()).hexdigest();obj=index.parent/row['object']
   if signature!=row['signature']or not obj.is_file()or sha(obj)!=row['object_sha256']:continue
   files.update([index,obj])
 for name in ['naomi_session_replay/session-replay','naomi_perf/cpu-profile','naomi_perf/baseline/cpu-profile','naomi_perf/baseline/flat_profile.json','naomi_perf/presentation.asm','naomi_patch09/vmu-probe','naomi_patch09/vmu-files-test','naomi_patch09/vmu-policy-test','naomi_patch09/vmu-menu-review','naomi_patch09/native-control-test','naomi_patch09/packet-review']:
  files.add(ROOT/'build'/name)
 rows=[]
 for p in sorted(files):
  name=str(p.relative_to(ROOT));digest=sha(p)
  if previous.get(name,{}).get('sha256')!=digest:rows.append(dict(path=name,bytes=p.stat().st_size,sha256=digest,mode=p.stat().st_mode&0o777))
 archive=ROOT/'cache/build/beta09_naomi_delta.tar.xz';pending=archive.with_suffix('.partial')
 with tarfile.open(pending,'w:xz',preset=3)as t:
  data=(json.dumps(dict(files=rows,anchor=str(anchor.relative_to(ROOT)),anchor_sha256=sha(anchor),shipping=False),indent=2)+'\n').encode();info=tarfile.TarInfo('BUILD_CACHE.json');info.size=len(data);t.addfile(info,io.BytesIO(data))
  for r in rows:t.add(ROOT/r['path'],arcname=r['path'],recursive=False)
 with tarfile.open(pending)as t:
  for r in rows:
   if hashlib.sha256(t.extractfile(r['path']).read()).hexdigest()!=r['sha256']:raise ValueError('Warm cache differs: '+r['path'])
 pending.replace(archive);record=dict(path=str(archive.relative_to(ROOT)),sha256=sha(archive),bytes=archive.stat().st_size,changed_files=len(rows),anchor=str(anchor.relative_to(ROOT)),anchor_sha256=sha(anchor),all_payloads_verified=True,shipping=False)
 (ROOT/'reference/beta09_naomi_build_cache.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record,indent=2))
if __name__=='__main__':main()
