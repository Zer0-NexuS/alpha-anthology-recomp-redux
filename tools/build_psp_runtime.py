#!/usr/bin/env python3
"""Incrementally build the pinned PSP runtime without the translator toolchain."""
from pathlib import Path
import argparse,concurrent.futures,hashlib,json,subprocess
from build_cache_guard import compiler_identity,reusable_object,record_object,record_link,file_records
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--compiler',default='cc');p.add_argument('--archiver',default='ar');p.add_argument('--work',type=Path,default=ROOT/'build/psp_native_sdk');p.add_argument('--jobs',type=int,default=4);p.add_argument('--gpu-only',action='store_true');p.add_argument('--max-wide-reference',action='store_true',help='Developer-only 512x224 raster oracle; never a player backend');a=p.parse_args()
 if a.gpu_only and a.max_wide_reference:raise ValueError('A hardware-only player cannot include a raster oracle')
 pin=ROOT/'third_party/psprecomp';work=a.work.resolve();work.mkdir(parents=True,exist_ok=True)
 flags=['-std=gnu11','-O2','-ffunction-sections','-fdata-sections','-DPSPRECOMP_REAL_THREADS=1','-DPSPRECOMP_TRACE=1','-I'+str(pin/'include')]
 if a.gpu_only:flags+=['-DPSPRECOMP_GPU_ONLY=1']
 if a.max_wide_reference:flags+=['-DPSPRECOMP_MAX_WIDE_REFERENCE=1']
 compiler=compiler_identity(a.compiler);header_paths=sorted((pin/'include').rglob('*.h'))+sorted((pin/'src').rglob('*.h'));headers=b''.join(p.read_bytes()for p in header_paths)
 def one(src):
  out=work/(src.stem+'.o');stamp=out.with_suffix('.sha256');key=hashlib.sha256(compiler+repr(flags).encode()+headers+src.read_bytes()).hexdigest()
  if not out.exists()or not stamp.exists()or stamp.read_text()!=key or not reusable_object(out,key):
   before=file_records([src,*header_paths]);dep=out.with_suffix('.d')
   subprocess.run([a.compiler,*flags,'-MMD','-MF',str(dep),'-c',str(src),'-o',str(out)],check=True);record_object(out,key,src,dep,before);stamp.write_text(key)
  return out
 sources=sorted((pin/'src').glob('*.c'))+sorted((pin/'src/hle').glob('*.c'))
 with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs)as pool:objects=list(pool.map(one,sources))
 out=work/'libpsprecomp.a';command=[a.archiver,'rcs',str(out),*map(str,objects)];subprocess.run(command,check=True)
 record_link(out,a.archiver,command,objects)
 print(json.dumps(dict(path=str(out),sources=len(objects),sha256=hashlib.sha256(out.read_bytes()).hexdigest(),real_threads=True,gpu_only=a.gpu_only)))
if __name__=='__main__':main()
