"""Retain the working native/Windows caches without changing any parent."""
import argparse,json,tarfile
from pathlib import Path
from cache_naomi121_build import ROOT,sha,write_cache
from cache_beta134_build import metadata
def main():
 p=argparse.ArgumentParser();p.add_argument('action',choices=['save','restore']);a=p.parse_args()
 record=ROOT/'reference/gold_rules135_build_cache.json';archive=ROOT/'cache/build/gold_rules135_build.tar.xz'
 if a.action=='save':
  assert not record.exists()and not archive.exists()
  from build_cache_guard import verify_link
  for target in ['collection_windows/AlphaAnthology.exe','publicity_native/AlphaPublicity','gold_rules_native/gold_rules_family','gold_rules_native/alpha2_meter_capture']:verify_link(ROOT/'build'/target)
  parent=ROOT/'cache/build/beta134_build.tar.xz';anchors=metadata(parent)['anchors']+[dict(path=parent.relative_to(ROOT).as_posix(),sha256=sha(parent))];baseline={}
  for r in anchors:
   path=ROOT/r['path'];assert sha(path)==r['sha256']
   for old in metadata(path)['files']:
    prefix='build/collection_windows/'if path.name=='collection_windows_aot.tar.xz'else''
    baseline[prefix+old['path']]=old['sha256']
  files=[]
  for folder in ['collection_windows','publicity_native','gold_rules_native']:
   for f in sorted((ROOT/'build'/folder).glob('*')):
    if f.is_file()and (f.suffix in {'.o','.d','.sha256','.json','.exe'}or f.name in {'AlphaPublicity','gold_rules_family','alpha2_meter_capture'})and baseline.get(f.relative_to(ROOT).as_posix())!=sha(f):files.append(f)
  files+=sorted((ROOT/'build/gold_rules_alpha2/meters').glob('*.ppm'))
  row=write_cache(archive.name,files,dict(anchors=anchors,platform='Working Windows collection and private native diagnostics; not a published patch',content_bound_objects_and_link=True,windows_execution_verified=False),checkpoint=135)
  record.write_text(json.dumps(dict(source_checkpoint=135,shipping=False,archive=row),indent=2)+'\n');print(json.dumps(row,indent=2));return
 row=json.loads(record.read_text())['archive'];assert sha(archive)==row['sha256']
 with tarfile.open(archive)as t:
  m=json.load(t.extractfile('BUILD_CACHE.json'))
  for r in m['anchors']:assert sha(ROOT/r['path'])==r['sha256']
  for r in m['files']:
   rel=Path(r['path']);assert not rel.is_absolute()and'..'not in rel.parts;b=t.extractfile(r['path']).read();assert len(b)==r['bytes']
   import hashlib
   assert hashlib.sha256(b).hexdigest()==r['sha256'];dest=ROOT/rel;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(b);dest.chmod(r['mode'])
 print('Restored checked135 working caches. Maintained builders still validate their current inputs.')
if __name__=='__main__':main()
