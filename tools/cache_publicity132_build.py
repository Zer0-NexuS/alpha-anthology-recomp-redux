"""Immutable guarded CP Changer background build recovery."""
import argparse,json,tarfile,hashlib
from pathlib import Path
from cache_naomi121_build import ROOT,sha,write_cache
def main():
 p=argparse.ArgumentParser();p.add_argument('action',choices=['save','restore']);a=p.parse_args();record=ROOT/'reference/publicity132_build_cache.json';archive=ROOT/'cache/build/publicity132_build.tar.xz'
 if a.action=='save':
  assert not record.exists()and not archive.exists()
  from build_cache_guard import verify_link
  for folder in ['publicity_windows','publicity_native']:verify_link(ROOT/'build'/folder/('AlphaPublicity.exe'if folder.endswith('windows')else'AlphaPublicity'))
  files=[f for folder in ['publicity_windows','publicity_native']for f in sorted((ROOT/'build'/folder).glob('*'))if f.is_file()and(f.suffix in ['.o','.d','.sha256','.json','.exe']or f.name=='AlphaPublicity')]
  files +=[ROOT/'build/publicity20'/n for n in ['Valid_Before','widescreen_before.h','widescreen_before_resolved.h','private_before.cpp','graphics-replay']]
  row=write_cache(archive.name,files,dict(platform='Windows x64 CP Changer19 background correction plus private original-graphics replay helpers',content_bound_objects_and_link=True,windows_execution_verified=False),checkpoint=132)
  record.write_text(json.dumps(dict(source_checkpoint=132,shipping=False,archive=row),indent=2)+'\n');print(json.dumps(row,indent=2));return
 row=json.loads(record.read_text())['archive'];assert sha(archive)==row['sha256']
 with tarfile.open(archive)as t:
  for r in json.load(t.extractfile('BUILD_CACHE.json'))['files']:
   rel=Path(r['path']);assert not rel.is_absolute()and'..'not in rel.parts
   b=t.extractfile(r['path']).read();assert len(b)==r['bytes']and hashlib.sha256(b).hexdigest()==r['sha256'];dest=ROOT/rel;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(b);dest.chmod(r['mode'])
 print('Verified CP Changer132 warm cache restored; builders still validate current object/input content.')
if __name__=='__main__':main()
