#!/usr/bin/env python3
"""Immutable warm build delta for selector/Changer16, above Source122."""
import argparse,hashlib,json,tarfile
from pathlib import Path
from cache_naomi121_build import ROOT,sha,write_cache
def main():
 p=argparse.ArgumentParser();p.add_argument('action',choices=['save','restore']);a=p.parse_args();record=ROOT/'reference/publicity123_build_cache.json'
 if a.action=='restore':
  row=json.loads(record.read_text())['archive'];archive=ROOT/row['path'];assert sha(archive)==row['sha256']
  with tarfile.open(archive)as t:
   meta=json.load(t.extractfile('BUILD_CACHE.json'))
   for anchor in meta['anchors']:assert sha(ROOT/anchor['path'])==anchor['sha256']
   for r in meta['files']:
    rel=Path(r['path']);assert not rel.is_absolute()and'..'not in rel.parts;b=t.extractfile(r['path']).read();assert len(b)==r['bytes']and hashlib.sha256(b).hexdigest()==r['sha256'];target=ROOT/rel;target.parent.mkdir(parents=True,exist_ok=True)
    if target.is_symlink():target.unlink()
    target.write_bytes(b);target.chmod(r['mode'])
  print('Verified Source123 warm cache restored.');return
 baseline={};anchors=[]
 for name in ['collection_windows_aot.tar.xz','menu118_windows.tar.xz','dreamcast_windows_aot.tar.xz','regression119_windows.tar.xz','native120_windows.tar.xz','native121_windows.tar.xz','native122_windows.tar.xz']:
  f=ROOT/'cache/build'/name;anchors.append(dict(path=f.relative_to(ROOT).as_posix(),sha256=sha(f)))
  with tarfile.open(f)as t:
   for r in json.load(t.extractfile('BUILD_CACHE.json'))['files']:
    baseline[('build/collection_windows/'if name=='collection_windows_aot.tar.xz'else'')+r['path']]=r['sha256']
 files=[]
 for folder in ['build/collection_windows','build/publicity_windows','build/publicity_native']:
  for f in sorted((ROOT/folder).glob('*')):
   if f.is_file()and(f.suffix in {'.o','.d','.sha256','.exe'}or f.name=='AlphaPublicity')and baseline.get(f.relative_to(ROOT).as_posix())!=sha(f):files.append(f)
 for name in ['options-test','selector-menu-test','swapchain-test','layout-trace']:
  files.append(ROOT/'build/publicity16'/name)
 row=write_cache('publicity123_build.tar.xz',files,dict(anchors=anchors,platform='Windows x64 selector/Changer16 plus private native/menu diagnostic caches',windows_execution_verified=False),checkpoint=123)
 record.write_text(json.dumps(dict(source_checkpoint=123,shipping=False,archive=row),indent=2)+'\n');print(json.dumps(row,indent=2))
if __name__=='__main__':main()
