#!/usr/bin/env python3
"""Build and run the no-firmware native cold-start acceptance probe."""
import argparse
from pathlib import Path
import subprocess
from build_saturn_desktop import ROOT,REF,MAIN,SOUND
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--fields',type=int,default=600);p.add_argument('--build-only',action='store_true');a=p.parse_args()
 out=Path('/tmp/alpha-saturn-native-startup');out.mkdir(exist_ok=True)
 include=[REF/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include']
 objects=[*sorted((MAIN/'objects').glob('*.o')),*sorted((SOUND/'objects').glob('*.o')),*[f for f in REF.glob('*.o') if f.name not in {'bios.o','sh2_interp.o','sh2_decoder.o','m68k.o'}],Path('/tmp/alpha-saturn-canvas/canvas_composite.o')]
 sources=[ROOT/'tests/saturn_native_startup.c',*[ROOT/'src/saturn'/n for n in ['runtime.c','canvas.c','canvas_raster.c']]]
 exe=out/'native-startup'
 subprocess.run(['cc','-std=gnu11','-O2','-Wall','-Wextra','-Werror','-DALPHA_SATURN_DIAGNOSTICS',*['-I'+str(i) for i in include],*map(str,sources+objects),'-Wl,--gc-sections','-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-lm','-o',str(exe)],check=True)
 symbols=subprocess.check_output(['nm',str(exe)],text=True).split()
 for name in ['bios_rom_load','bios_reset_vector','bios_hle_install','bios_hle_call','sh2_decode','sh2_step_impl','alpha_sound_semantics']:
  if name in symbols:raise RuntimeError('Unexpected firmware/generic CPU symbol: '+name)
 if not a.build_only:
  run=subprocess.run([str(exe),str(ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd'),str(a.fields),str(out/'frame')],capture_output=True,text=True)
  log=ROOT/'evidence/saturn_native_startup.log';log.write_text(run.stdout+run.stderr);print(run.stdout+run.stderr)
  raise SystemExit(run.returncode)
if __name__=='__main__':main()
