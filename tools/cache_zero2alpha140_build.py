"""Preserve the unfinished Zero2Alpha candidate and its exact diagnostic state."""
import argparse,hashlib,json,tarfile
from pathlib import Path
from cache_naomi121_build import ROOT,sha,write_cache
from cache_beta134_build import metadata
def main():
 p=argparse.ArgumentParser();p.add_argument('action',choices=['save','restore']);a=p.parse_args()
 record=ROOT/'reference/zero2alpha140_build_cache.json';archive=ROOT/'cache/build/zero2alpha140_build.tar.xz'
 if a.action=='save':
  assert not archive.exists()and not record.exists()
  from build_cache_guard import verify_link
  targets=['collection_windows/AlphaAnthology.exe','gold_rules_native/zero2alpha_gold_review','gold_rules_native/zero2alpha_meter_capture','gold_rules_native/zero2alpha_gen_control']
  for target in targets:verify_link(ROOT/'build'/target)
  parent=ROOT/'cache/build/zero2alpha139_build.tar.xz';anchors=metadata(parent)['anchors']+[dict(path=parent.relative_to(ROOT).as_posix(),sha256=sha(parent))];baseline={}
  for r in anchors:
   f=ROOT/r['path'];assert sha(f)==r['sha256']
   for old in metadata(f)['files']:baseline[('build/collection_windows/'if f.name=='collection_windows_aot.tar.xz'else'')+old['path']]=old['sha256']
  files=[];names={Path(t).name for t in targets}
  for folder in ['collection_windows','gold_rules_native']:
   for f in sorted((ROOT/'build'/folder).glob('*')):
    if f.is_file()and not f.name.startswith('trace_zero2alpha_')and(f.suffix in {'.o','.d','.sha256','.json','.exe'}or f.name in names)and baseline.get(f.relative_to(ROOT).as_posix())!=sha(f):files.append(f)
  for folder in ['build/zero2alpha_gold','build/gold_rules_alpha2']:
   files.extend(f for f in sorted((ROOT/folder).rglob('*'))if f.is_file()and baseline.get(f.relative_to(ROOT).as_posix())!=sha(f))
  files.extend(f for f in sorted((ROOT/'build').glob('zero2alpha*.log'))if f.is_file())
  row=write_cache(archive.name,files,dict(anchors=anchors,platform='Unfinished Windows/native Zero2Alpha candidate and private diagnostics; not a release',task2_complete=False,content_bound_objects_and_link=True,windows_runtime_fps_claim=False),checkpoint=140)
  record.write_text(json.dumps(dict(source_checkpoint=140,shipping=False,task2_complete=False,archive=row),indent=2)+'\n');print(json.dumps(row,indent=2));return
 row=json.loads(record.read_text())['archive'];assert sha(archive)==row['sha256']
 with tarfile.open(archive)as t:
  m=json.load(t.extractfile('BUILD_CACHE.json'))
  for r in m['anchors']:assert sha(ROOT/r['path'])==r['sha256']
  for r in m['files']:
   rel=Path(r['path']);assert not rel.is_absolute()and'..'not in rel.parts;b=t.extractfile(r['path']).read();assert len(b)==r['bytes']and hashlib.sha256(b).hexdigest()==r['sha256'];dest=ROOT/rel;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(b);dest.chmod(r['mode'])
 print('Restored unfinished140 candidate/diagnostics. Builders recheck current content; Chun mirror and Gen Mantis controls / exact corner acceptance remain open.')
if __name__=='__main__':main()
