"""Preserve current CP-only build and native evidence above immutable135 anchors."""
import argparse,hashlib,json,tarfile
from pathlib import Path
from cache_naomi121_build import ROOT,sha,write_cache
from cache_beta134_build import metadata
def main():
 p=argparse.ArgumentParser();p.add_argument('action',choices=['save','restore']);a=p.parse_args();record=ROOT/'reference/cp_gold136_build_cache.json';archive=ROOT/'cache/build/cp_gold136_build.tar.xz'
 if a.action=='save':
  assert not record.exists()and not archive.exists()
  from build_cache_guard import verify_link
  for target in ['publicity_windows/AlphaPublicity.exe','publicity_native/AlphaPublicity','publicity_native/publicity_graphics_replay','publicity_native/publicity_scene_trace']:verify_link(ROOT/'build'/target)
  parent=ROOT/'cache/build/gold_rules135_build.tar.xz';anchors=metadata(parent)['anchors']+[dict(path=parent.relative_to(ROOT).as_posix(),sha256=sha(parent))];baseline={}
  for r in anchors:
   path=ROOT/r['path'];assert sha(path)==r['sha256']
   for old in metadata(path)['files']:baseline[('build/collection_windows/'if path.name=='collection_windows_aot.tar.xz'else'')+old['path']]=old['sha256']
  files=[]
  for folder in ['publicity_windows','publicity_native']:
   for f in sorted((ROOT/'build'/folder).glob('*')):
    if f.is_file()and(f.suffix in {'.o','.d','.sha256','.json','.exe'}or f.name in {'AlphaPublicity','publicity_graphics_replay','publicity_scene_trace'})and baseline.get(f.relative_to(ROOT).as_posix())!=sha(f):files.append(f)
  # Retain exact ordered graphics packets, policy companions and traces,
  # without redundant scaled screenshots or temporary replays.
  for folder in ['build/publicity_gold','build/publicity24/attract-usa-final-signed-x','build/publicity24/attract-japan-final-signed-x']:
   files.extend(f for f in sorted((ROOT/folder).rglob('*'))if f.is_file()and(f.suffix in {'.graphics','.options'}or f.name in {'trace.txt','console.log'}or f.suffix=='.png'and'native'in f.parts))
  row=write_cache(archive.name,files,dict(anchors=anchors,platform='Working CP Changer Windows candidate and private native GPU evidence; not a release',content_bound_objects_and_link=True,windows_execution_verified=False),checkpoint=136)
  record.write_text(json.dumps(dict(source_checkpoint=136,shipping=False,archive=row),indent=2)+'\n');print(json.dumps(row,indent=2));return
 row=json.loads(record.read_text())['archive'];assert sha(archive)==row['sha256']
 with tarfile.open(archive)as t:
  m=json.load(t.extractfile('BUILD_CACHE.json'))
  for r in m['anchors']:assert sha(ROOT/r['path'])==r['sha256']
  for r in m['files']:
   rel=Path(r['path']);assert not rel.is_absolute()and'..'not in rel.parts;b=t.extractfile(r['path']).read();assert len(b)==r['bytes']and hashlib.sha256(b).hexdigest()==r['sha256'];dest=ROOT/rel;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(b);dest.chmod(r['mode'])
 print('Restored checked136 CP-only caches. Maintained builders still check all current input bytes.')
if __name__=='__main__':main()
