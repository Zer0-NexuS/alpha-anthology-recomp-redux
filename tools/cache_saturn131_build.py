"""Immutable guarded Saturn build and private graphics replay recovery."""
import argparse,json,tarfile,hashlib
from pathlib import Path
from cache_naomi121_build import ROOT,sha,write_cache
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('action',choices=['save','restore']);a=p.parse_args()
 record=ROOT/'reference/saturn131_build_cache.json';archive=ROOT/'cache/build/saturn131_build.tar.xz'
 if a.action=='save':
  assert not record.exists()and not archive.exists(),'Immutable checkpoint already exists'
  from build_cache_guard import verify_link
  verify_link(ROOT/'build/saturn_windows/AlphaSaturn.exe')
  files=[f for f in sorted((ROOT/'build/saturn_windows').rglob('*'))if f.is_file()and(f.suffix in {'.o','.d','.sha256','.json','.exe','.dll'}or f.name=='link.rsp')]
  files += [ROOT/'build/saturn_gpu_stream_mednafen_gpu/stream-check_ism_final',ROOT/'build/saturn_native_scene/replay',ROOT/'build/saturn20/contract/native-background']
  row=write_cache(archive.name,files,dict(platform='Windows x64 Saturn19 native-height and post-win ISM correction; private graphics replay diagnostics',content_bound_objects_and_link=True,windows_execution_verified=False),checkpoint=131)
  record.write_text(json.dumps(dict(source_checkpoint=131,shipping=False,archive=row),indent=2)+'\n');print(json.dumps(row,indent=2));return
 row=json.loads(record.read_text())['archive'];assert sha(archive)==row['sha256']
 with tarfile.open(archive)as t:
  m=json.load(t.extractfile('BUILD_CACHE.json'))
  for r in m['files']:
   rel=Path(r['path']);assert not rel.is_absolute()and'..'not in rel.parts
   data=t.extractfile(r['path']).read();assert len(data)==r['bytes']and hashlib.sha256(data).hexdigest()==r['sha256']
   dest=ROOT/rel;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(data);dest.chmod(r['mode'])
 print('Verified Saturn131 cache restored. Builders still validate all current input/object content.')
if __name__=='__main__':main()
