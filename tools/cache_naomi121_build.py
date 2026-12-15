#!/usr/bin/env python3
"""Preserve the new warm caches without changing immutable recovery anchors."""
import argparse,hashlib,io,json,tarfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def sha(p):
 with Path(p).open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()
def write_cache(name,files,extra,checkpoint=121):
 archive=ROOT/'cache/build'/name;pending=archive.with_suffix('.partial')
 rows=[dict(path=p.relative_to(ROOT).as_posix(),bytes=p.stat().st_size,sha256=sha(p),mode=p.stat().st_mode&0o777)for p in files]
 meta=dict(files=rows,source_checkpoint=checkpoint,shipping=False,**extra)
 with tarfile.open(pending,'w:xz',preset=3,dereference=True)as t:
  data=(json.dumps(meta,indent=2)+'\n').encode();info=tarfile.TarInfo('BUILD_CACHE.json');info.size=len(data);t.addfile(info,io.BytesIO(data))
  for r in rows:t.add(ROOT/r['path'],arcname=r['path'],recursive=False)
 with tarfile.open(pending)as t:
  for r in rows:
   b=t.extractfile(r['path']).read();assert len(b)==r['bytes']and hashlib.sha256(b).hexdigest()==r['sha256']
 pending.replace(archive);return dict(path=archive.relative_to(ROOT).as_posix(),bytes=archive.stat().st_size,sha256=sha(archive),files=len(rows),all_payloads_verified=True,**extra)
def main():
 p=argparse.ArgumentParser();p.add_argument('action',choices=['save','restore']);a=p.parse_args();record=ROOT/'reference/naomi121_build_cache.json'
 if a.action=='restore':
  for row in json.loads(record.read_text())['archives']:
   archive=ROOT/row['path'];assert sha(archive)==row['sha256']
   with tarfile.open(archive)as t:
    meta=json.load(t.extractfile('BUILD_CACHE.json'))
    for anchor in meta.get('anchors',[]):assert sha(ROOT/anchor['path'])==anchor['sha256']
    for r in meta['files']:
     rel=Path(r['path']);assert not rel.is_absolute()and'..'not in rel.parts
     b=t.extractfile(r['path']).read();assert len(b)==r['bytes']and hashlib.sha256(b).hexdigest()==r['sha256']
     target=ROOT/rel;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(b);target.chmod(r['mode'])
   print('Verified cache restored:',row['path'],row['files'])
  return
 anchors=[];baseline={}
 for name in ['collection_windows_aot.tar.xz','menu118_windows.tar.xz','dreamcast_windows_aot.tar.xz','regression119_windows.tar.xz','native120_windows.tar.xz']:
  path=ROOT/'cache/build'/name;anchors.append(dict(path=path.relative_to(ROOT).as_posix(),sha256=sha(path)))
  with tarfile.open(path)as t:
   for r in json.load(t.extractfile('BUILD_CACHE.json'))['files']:
    key=('build/collection_windows/'if name=='collection_windows_aot.tar.xz'else'')+r['path'];baseline[key]=r['sha256']
 assert anchors[-1]['sha256']=='667fcda7bf6c6acd60bae5f0f3895aa52c6af66cc77c426cc5f8f0cf822b10a4'
 files=[]
 for folder in ['collection_windows','publicity_windows','naomi_windows','dreamcast_windows','max_windows']:
  for f in sorted((ROOT/'build'/folder).rglob('*')):
   if f.is_file()and f.suffix in {'.o','.d','.sha256','.json','.exe','.a'}and baseline.get(f.relative_to(ROOT).as_posix())!=sha(f):files.append(f)
 windows=write_cache('native121_windows.tar.xz',files,dict(anchors=anchors,platform='Windows x64'))
 files=[]
 for folder in ['build/naomi_native_services/objects','build/naomi_perf/objects']:
  files.extend(f for f in sorted((ROOT/folder).rglob('*'))if f.is_file()and f.suffix in {'.o','.json'})
 for folder in ['baseline','prepared']:
  root=ROOT/'build/naomi_perf'/folder
  files.extend(f for f in [root/'cpu-profile',root/'run/cpu-pcs.bin',root/'run/process-maps.txt']if f.is_file())
 files.extend(sorted((ROOT/'build/naomi_perf/baseline/run').glob('vram-*.bin')))
 profile=write_cache('naomi121_private_profile.tar.xz',files,dict(platform='Private Linux CPU diagnostic only; not a player',graphics_disabled=True,windows_performance_evidence=False))
 result=dict(source_checkpoint=121,shipping=False,archives=[windows,profile]);record.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
