#!/usr/bin/env python3
"""Retain the incremental collection objects and checked binary for recovery."""
import argparse,hashlib,io,json,tarfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def sha(p):
 with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--work',type=Path,default=ROOT/'build/collection_windows')
 p.add_argument('--archive',type=Path,default=ROOT/'cache/build/collection_windows_aot.tar.xz')
 a=p.parse_args();exe=a.work/'AlphaAnthology.exe'
 if not exe.is_file() or exe.read_bytes()[:2]!=b'MZ':raise SystemExit('Build the Windows collection first')
 files=[f for f in sorted(a.work.iterdir()) if f.is_file() and (f.suffix in {'.o','.d','.sha256'} or f.name=='AlphaAnthology.exe')]
 rows=[dict(path=f.name,bytes=f.stat().st_size,sha256=sha(f)) for f in files]
 build=dict(binary=exe.name,sha256=sha(exe),objects=sum(f.suffix=='.o' for f in files),windows_runtime_verified=False)
 manifest=dict(shipping=False,source_root=str(ROOT),files=rows,build=build,builder_sha256=sha(ROOT/'tools/build_board_check.py'),dependency_stamps_revalidated_by_builder=True)
 a.archive.parent.mkdir(parents=True,exist_ok=True);pending=a.archive.with_suffix('.partial')
 with tarfile.open(pending,'w:xz',preset=3) as t:
  data=(json.dumps(manifest,indent=2)+'\n').encode();m=tarfile.TarInfo('BUILD_CACHE.json');m.size=len(data);t.addfile(m,io.BytesIO(data))
  for row in rows:t.add(a.work/row['path'],arcname=row['path'],recursive=False)
 with tarfile.open(pending,'r:xz') as t:
  for row in rows:
   data=t.extractfile(row['path']).read()
   if len(data)!=row['bytes'] or hashlib.sha256(data).hexdigest()!=row['sha256']:raise SystemExit('Collection cache verification failed')
 pending.replace(a.archive)
 result=dict(path=str(a.archive.relative_to(ROOT)),bytes=a.archive.stat().st_size,sha256=sha(a.archive),payload_files=len(rows),all_payloads_verified=True,shipping=False,build=build)
 (ROOT/'evidence/collection_windows_cache.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
