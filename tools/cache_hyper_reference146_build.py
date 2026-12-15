"""Preserve HYPER's private native evidence; Windows candidate remains Source144."""
import argparse,hashlib,json,tarfile
from pathlib import Path
from cache_naomi121_build import ROOT,sha,write_cache
from cache_beta134_build import metadata
def main():
 p=argparse.ArgumentParser();p.add_argument('action',choices=['save','restore']);a=p.parse_args()
 record=ROOT/'reference/hyper_reference146_build_cache.json';archive=ROOT/'cache/build/hyper_reference146_build.tar.xz'
 if a.action=='save':
  assert not archive.exists()and not record.exists()
  from build_cache_guard import verify_link
  targets=['hyper_reference_review','hyper_ism_meter_review','hyper_reference_selection']
  for target in targets:verify_link(ROOT/'build/collection_review_native'/target)
  verify_link(ROOT/'build/collection_windows/AlphaAnthology.exe');assert sha(ROOT/'build/collection_windows/AlphaAnthology.exe')=='c3c3eb3c8de9732ba01460ff5ce7cffcd5dc55e8e0852272a69b78b0b5291c12'
  parent=ROOT/'cache/build/upper_reference145_build.tar.xz';anchors=metadata(parent)['anchors']+[dict(path=parent.relative_to(ROOT).as_posix(),sha256=sha(parent))];baseline={}
  for r in anchors:
   f=ROOT/r['path'];assert sha(f)==r['sha256']
   for old in metadata(f)['files']:baseline[('build/collection_windows/'if f.name=='collection_windows_aot.tar.xz'else'')+old['path']]=old['sha256']
  files=[]
  for f in sorted((ROOT/'build/collection_review_native').glob('*')):
   if f.is_file()and(f.suffix in {'.o','.d','.sha256','.json'}or f.name in targets)and baseline.get(f.relative_to(ROOT).as_posix())!=sha(f):files.append(f)
  files.extend(f for f in sorted((ROOT/'build/hyper_reference146').rglob('*'))if f.is_file())
  files.extend(f for f in sorted((ROOT/'build').glob('hyper*.log'))if f.is_file())
  files.append(ROOT/'build/hyper-146-runtime-provenance.json')
  row=write_cache(archive.name,files,dict(anchors=anchors,platform='Private HYPER graphics-only native diagnostics; Windows candidate is unchanged Source144',hyper_reference_complete=True,native_audio_mixing_excluded=True,content_bound_objects_and_link=True,windows_runtime_fps_claim=False),checkpoint=146)
  record.write_text(json.dumps(dict(source_checkpoint=146,shipping=False,hyper_reference_complete=True,native_audio_mixing_excluded=True,archive=row),indent=2)+'\n');print(json.dumps(row,indent=2));return
 row=json.loads(record.read_text())['archive'];assert sha(archive)==row['sha256']
 with tarfile.open(archive)as t:
  m=json.load(t.extractfile('BUILD_CACHE.json'))
  for r in m['anchors']:assert sha(ROOT/r['path'])==r['sha256']
  for r in m['files']:
   rel=Path(r['path']);assert not rel.is_absolute()and'..'not in rel.parts;b=t.extractfile(r['path']).read();assert len(b)==r['bytes']and hashlib.sha256(b).hexdigest()==r['sha256'];dest=ROOT/rel;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(b);dest.chmod(r['mode'])
 print('Restored HYPER_146 private native diagnostics. Recheck current content; continue task3.')
if __name__=='__main__':main()
