"""Preserve Alpha3's current Windows candidate and private native audit cache."""
import argparse,hashlib,json,tarfile
from pathlib import Path
from cache_naomi121_build import ROOT,sha,write_cache
from cache_beta134_build import metadata
def main():
 p=argparse.ArgumentParser();p.add_argument('action',choices=['save','restore']);a=p.parse_args()
 record=ROOT/'reference/alpha3_reference144_build_cache.json';archive=ROOT/'cache/build/alpha3_reference144_build.tar.xz'
 if a.action=='save':
  assert not archive.exists()and not record.exists()
  from build_cache_guard import verify_link
  targets=['collection_windows/AlphaAnthology.exe','collection_review_native/alpha3_arcade_final_review','collection_review_native/alpha3_ism_meter_review']
  for target in targets:verify_link(ROOT/'build'/target)
  parent=ROOT/'cache/build/alpha2_reference143_build.tar.xz';anchors=metadata(parent)['anchors']+[dict(path=parent.relative_to(ROOT).as_posix(),sha256=sha(parent))];baseline={}
  for r in anchors:
   f=ROOT/r['path'];assert sha(f)==r['sha256']
   for old in metadata(f)['files']:baseline[('build/collection_windows/'if f.name=='collection_windows_aot.tar.xz'else'')+old['path']]=old['sha256']
  files=[];names={Path(t).name for t in targets}
  for folder in ['collection_windows','collection_review_native']:
   for f in sorted((ROOT/'build'/folder).glob('*')):
    if f.is_file()and(f.suffix in {'.o','.d','.sha256','.json','.exe'}or f.name in names)and baseline.get(f.relative_to(ROOT).as_posix())!=sha(f):files.append(f)
  files.extend(f for f in sorted((ROOT/'build/alpha3_reference144').rglob('*'))if f.is_file())
  files.extend(f for f in sorted((ROOT/'build').glob('alpha3*.log'))if f.is_file())
  files.append(ROOT/'build/alpha3-144-runtime-provenance.json')
  row=write_cache(archive.name,files,dict(anchors=anchors,platform='Verified Alpha3 Windows candidate and private native diagnostics; not a release',alpha3_reference_complete=True,content_bound_objects_and_link=True,windows_runtime_fps_claim=False),checkpoint=144)
  record.write_text(json.dumps(dict(source_checkpoint=144,shipping=False,alpha3_reference_complete=True,archive=row),indent=2)+'\n');print(json.dumps(row,indent=2));return
 row=json.loads(record.read_text())['archive'];assert sha(archive)==row['sha256']
 with tarfile.open(archive)as t:
  m=json.load(t.extractfile('BUILD_CACHE.json'))
  for r in m['anchors']:assert sha(ROOT/r['path'])==r['sha256']
  for r in m['files']:
   rel=Path(r['path']);assert not rel.is_absolute()and'..'not in rel.parts;b=t.extractfile(r['path']).read();assert len(b)==r['bytes']and hashlib.sha256(b).hexdigest()==r['sha256'];dest=ROOT/rel;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(b);dest.chmod(r['mode'])
 print('Restored Alpha3_144 candidate and diagnostics. Builders recheck current content; continue task3.')
if __name__=='__main__':main()
