#!/usr/bin/env python3
"""Retain the exact MAX17/selector17 warm build delta above Source123."""
import argparse,hashlib,json,tarfile
from pathlib import Path
from cache_naomi121_build import ROOT,sha,write_cache
def main():
 p=argparse.ArgumentParser();p.add_argument('action',choices=['save','restore']);a=p.parse_args();record=ROOT/'reference/max124_build_cache.json'
 if a.action=='restore':
  row=json.loads(record.read_text())['archive'];archive=ROOT/row['path'];assert sha(archive)==row['sha256']
  with tarfile.open(archive)as t:
   meta=json.load(t.extractfile('BUILD_CACHE.json'))
   for anchor in meta['anchors']:assert sha(ROOT/anchor['path'])==anchor['sha256']
   for r in meta['files']:
    rel=Path(r['path']);assert not rel.is_absolute()and'..'not in rel.parts;b=t.extractfile(r['path']).read();assert len(b)==r['bytes']and hashlib.sha256(b).hexdigest()==r['sha256'];target=ROOT/rel;target.parent.mkdir(parents=True,exist_ok=True)
    if target.is_symlink():target.unlink()
    target.write_bytes(b);target.chmod(r['mode'])
  print('Verified Source124 warm cache restored.');return
 baseline={};anchors=[]
 for name in ['collection_windows_aot.tar.xz','menu118_windows.tar.xz','dreamcast_windows_aot.tar.xz','regression119_windows.tar.xz','native120_windows.tar.xz','native121_windows.tar.xz','native122_windows.tar.xz','publicity123_build.tar.xz']:
  f=ROOT/'cache/build'/name;anchors.append(dict(path=f.relative_to(ROOT).as_posix(),sha256=sha(f)))
  with tarfile.open(f)as t:
   for r in json.load(t.extractfile('BUILD_CACHE.json'))['files']:baseline[('build/collection_windows/'if name=='collection_windows_aot.tar.xz'else'')+r['path']]=r['sha256']
 files=[]
 for folder in ['build/collection_windows','build/max_windows']:
  files.extend(f for f in sorted((ROOT/folder).glob('*'))if f.is_file()and f.suffix in {'.o','.d','.sha256','.exe'}and baseline.get(f.relative_to(ROOT).as_posix())!=sha(f))
 files.extend(ROOT/'build/max17'/n for n in ['frame-pacing','present-overlap'])
 row=write_cache('max124_build.tar.xz',files,dict(anchors=anchors,platform='Windows x64 MAX17/selector17; private pacing and concurrency diagnostics',windows_execution_verified=False),checkpoint=124)
 record.write_text(json.dumps(dict(source_checkpoint=124,shipping=False,archive=row),indent=2)+'\n');print(json.dumps(row,indent=2))
if __name__=='__main__':main()
