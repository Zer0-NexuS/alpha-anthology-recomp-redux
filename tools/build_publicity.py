#!/usr/bin/env python3
"""Incremental PUBLICITY-only native builder; tracing is a private development target."""
import argparse,concurrent.futures,hashlib,json,subprocess
from pathlib import Path
from build_cache_guard import compiler_identity,reusable_object,record_object,record_link,file_records,dependencies,verify_link
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser();p.add_argument('--compiler',default='g++');p.add_argument('--oracle',action='store_true');p.add_argument('--desktop',action='store_true');p.add_argument('--jobs',type=int,default=2);p.add_argument('--test-source',type=Path);a=p.parse_args()
 base=ROOT/'third_party/publicity-cps2recomp';win='mingw' in a.compiler
 if a.test_source and win:raise ValueError('Private native evidence helpers are excluded from Windows players')
 if not a.oracle:
  from publicity_native_generation import check
  check()
 if a.desktop:
  import sys
  subprocess.run([sys.executable,str(ROOT/'tools/check_publicity_shader_bindings.py')],check=True)
 work=ROOT/'build'/('publicity_windows' if win else 'publicity_oracle' if a.oracle else 'publicity_native');work.mkdir(parents=True,exist_ok=True)
 names=['machine/m68k.cpp','machine/machine.cpp','machine/eeprom.cpp','machine/cps1_sound.cpp','machine/sound_board.cpp','machine/soundtrack.cpp','sound/z80.cpp','sound/qsound.cpp','sound/driver.cpp','sound/okim6295.cpp','third_party/ymfm_opm.cpp','video/video.cpp','video/native.cpp','video/native_render.cpp','runtime/recomp.cpp','runtime/recomp_z80.cpp','runtime/game.cpp','recomp-common/settings.cpp']
 sources=[base/n for n in names]
 # Preserve the pinned graphics mapper without linking unrelated archive/crypto loaders.
 body=(base/'machine/romset.cpp').read_text().split('bool MakeGfxTable(',1)[1].split('bool ParseGfxMap(',1)[0]
 gfx=work/'gfx_table.cpp';text='#include "romset.h"\nnamespace cps2recomp {bool MakeGfxTable('+body+'\n}\n'
 if not gfx.exists()or gfx.read_text()!=text:gfx.write_text(text)
 sources +=[gfx,ROOT/'third_party/libchdr/deps/miniz-3.1.1/miniz.c']
 flags=['-std=c++20','-O2','-g0','-ffunction-sections','-fdata-sections','-DMINIZ_NO_STDIO','-I'+str(base/'runtime'),'-I'+str(base/'machine'),'-I'+str(base/'recomp-common')]
 if a.oracle:sources += [base/'runtime/no_blocks.cpp',base/'runtime/no_z80_blocks.cpp'];flags+=['-DPUBLICITY_ORACLE']
 else:
  sources+=sorted((ROOT/'cache/aot/publicity').glob('native_*.cpp'))+sorted((ROOT/'cache/aot/publicity_sound').glob('z80_*.cpp'))
  if not (ROOT/'cache/aot/publicity/native_table.cpp').exists():raise ValueError('Generate PUBLICITY AOT first')
  flags+=['-DCPS2RECOMP_STRICT_NATIVE','-I'+str(ROOT/'cache/aot/publicity'),'-I'+str(ROOT/'cache/aot/publicity_sound')]
 if a.desktop:
  flags+=['-DPUBLICITY_GPU_ONLY']
  sources += [a.test_source.resolve()if a.test_source else ROOT/'src/publicity_desktop.cpp',ROOT/'src/presentation_options.cpp',base/'port/gpu_picture.cpp',ROOT/'third_party/RecompHostKit/src/input.cpp',ROOT/'third_party/RecompHostKit/src/menu.cpp',ROOT/'third_party/RecompHostKit/src/overlay_sdl.cpp']
  sdk=ROOT/'third_party/RecompHostKit/vendor/windows' if win else ROOT/'cache/validation-sdk'
  flags+=['-I'+str(sdk/'include'),'-I'+str(ROOT/'third_party/RecompHostKit/include')]
 else:sources.append(a.test_source.resolve()if a.test_source else ROOT/'tests/publicity_probe.cpp')
 if win:flags+=['-D_WIN32_WINNT=0x0A00','-static']
 compiler_ids={c:compiler_identity(c)for c in {a.compiler,a.compiler.replace('clang++','clang').replace('g++','gcc')}}
 reused=rebuilt=0
 import threading
 counts=threading.Lock()
 def compile_one(s):
  nonlocal reused,rebuilt
  obj=work/(s.parent.name+'_'+s.stem+'.o');dep=obj.with_suffix('.d');stamp=obj.with_suffix('.sha256')
  ownflags=flags if s.suffix!='.c' else [v for v in flags if not v.startswith('-std=')]+['-std=c11']
  compiler=a.compiler if s.suffix!='.c' else a.compiler.replace('clang++','clang').replace('g++','gcc')
  def inputs():return dependencies(s,dep if dep.exists()else None)
  def signature():
   h=hashlib.sha256(compiler_ids[compiler]+repr(ownflags).encode())
   for path in inputs():h.update(str(path).encode());h.update(path.read_bytes()if path.is_file()else b'MISSING')
   return h.hexdigest()
  digest=signature()
  if obj.exists()and stamp.exists()and stamp.read_text()==digest and reusable_object(obj,digest):
   with counts:reused+=1
   return obj
  before=file_records([p for p in inputs()if p.is_file()])
  subprocess.run([compiler,*ownflags,'-MMD','-MF',str(dep),'-c',str(s),'-o',str(obj)],check=True)
  digest=signature();record_object(obj,digest,s,dep,before);stamp.write_text(digest)
  with counts:rebuilt+=1
  print('Built '+s.name,flush=True);return obj
 with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs)as pool:objects=list(pool.map(compile_one,sources))
 out=work/('AlphaPublicity.exe' if win else 'AlphaPublicity' if a.desktop else 'publicity_probe')
 if a.test_source:out=work/a.test_source.stem
 libs=[]
 if a.desktop:libs+=[str(sdk/'lib/libSDL3.dll.a')]if win else [str(sdk/'lib/libSDL3.so.0'),'-Wl,-rpath,'+str(sdk/'lib')]
 command=[a.compiler,*map(str,objects),'-Wl,--gc-sections',*(['-static','-mwindows','-Wl,--no-insert-timestamp']if win else []),*libs,*(['-lwinmm','-limm32','-lole32','-loleaut32','-lsetupapi','-lversion','-luuid']if win else ['-pthread','-ldl']),'-o',str(out)]
 record_link(out,a.compiler,command,objects,libs[:1]if a.desktop else [])
 verify_link(out)
 print(json.dumps(dict(executable=str(out),bytes=out.stat().st_size,sha256=hashlib.sha256(out.read_bytes()).hexdigest(),oracle=a.oracle,windows=win,reused_objects=reused,rebuilt_objects=rebuilt,content_bound_objects_and_link=True,timestamps_authorize_reuse=False)))
if __name__=='__main__':main()
