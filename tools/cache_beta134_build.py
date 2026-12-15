"""Immutable final Windows19 build delta above the retained source parents."""
import argparse,hashlib,json,tarfile
from pathlib import Path
from cache_naomi121_build import ROOT,sha,write_cache
def metadata(path):
 with tarfile.open(path,'r|xz')as t:
  for member in t:
   if member.name=='BUILD_CACHE.json':return json.load(t.extractfile(member))
 raise ValueError('Missing build-cache manifest: '+str(path))
def main():
 p=argparse.ArgumentParser();p.add_argument('action',choices=['save','restore']);a=p.parse_args();record=ROOT/'reference/beta134_build_cache.json';archive=ROOT/'cache/build/beta134_build.tar.xz'
 if a.action=='save':
  assert not archive.exists()and not record.exists();from build_cache_guard import verify_link
  for folder,name in [('collection_windows','AlphaAnthology.exe'),('publicity_windows','AlphaPublicity.exe'),('publicity_native','AlphaPublicity')]:verify_link(ROOT/'build'/folder/name)
  names=['collection_windows_aot.tar.xz','menu118_windows.tar.xz','dreamcast_windows_aot.tar.xz','regression119_windows.tar.xz','native120_windows.tar.xz','native121_windows.tar.xz','native122_windows.tar.xz','publicity123_build.tar.xz','max124_build.tar.xz','max125_build.tar.xz','publicity132_build.tar.xz','publicity133_build.tar.xz'];baseline={};anchors=[]
  for name in names:
   path=ROOT/'cache/build'/name;anchors.append(dict(path=path.relative_to(ROOT).as_posix(),sha256=sha(path)))
   for row in metadata(path)['files']:baseline[('build/collection_windows/'if name=='collection_windows_aot.tar.xz'else'')+row['path']]=row['sha256']
  files=[f for folder in ['collection_windows','publicity_windows','publicity_native']for f in sorted((ROOT/'build'/folder).glob('*'))if f.is_file()and(f.suffix in ['.o','.d','.sha256','.json','.exe']or f.name=='AlphaPublicity')and baseline.get(f.relative_to(ROOT).as_posix())!=sha(f)]
  files.append(ROOT/'build/publicity22/graphics-replay')
  row=write_cache(archive.name,files,dict(anchors=anchors,platform='Windows x64 official Beta02Patch19 selector and CP Changer; Saturn19 retained from131; private graphics helper',content_bound_objects_and_link=True,windows_execution_verified=False),checkpoint=134)
  record.write_text(json.dumps(dict(source_checkpoint=134,shipping=False,archive=row),indent=2)+'\n');print(json.dumps(row,indent=2));return
 row=json.loads(record.read_text())['archive'];assert sha(archive)==row['sha256']
 with tarfile.open(archive)as t:
  m=json.load(t.extractfile('BUILD_CACHE.json'))
  for r in m['anchors']:assert sha(ROOT/r['path'])==r['sha256']
  for r in m['files']:
   rel=Path(r['path']);assert not rel.is_absolute()and'..'not in rel.parts;b=t.extractfile(r['path']).read();assert len(b)==r['bytes']and hashlib.sha256(b).hexdigest()==r['sha256'];dest=ROOT/rel;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(b);dest.chmod(r['mode'])
 print('Restored checked134 build delta; normal builders still validate current input/object content.')
if __name__=='__main__':main()
