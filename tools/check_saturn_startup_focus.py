#!/usr/bin/env python3
from pathlib import Path
import subprocess,json,os
from build_saturn_desktop import ROOT,REF,MAIN,SOUND
work=ROOT/'build/saturn_startup_focus';work.mkdir(exist_ok=True);sdk=ROOT/'cache/validation-sdk';kit=ROOT/'third_party/RecompHostKit'
inc=[REF/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include',sdk/'include',kit/'include'];flags=['-O2','-ffunction-sections','-fdata-sections',*['-I'+str(i) for i in inc]]
objects=[]
for name in ['runtime','canvas','canvas_raster']:
 source=ROOT/'src/saturn'/(name+'.c');obj=work/(name+'.o');subprocess.run(['cc','-std=gnu11',*flags,'-c',str(source),'-o',str(obj)],check=True);objects.append(obj)
objects += [Path('/tmp/alpha-saturn-canvas/canvas_composite.o'),*sorted((MAIN/'objects').glob('*.o')),*sorted((SOUND/'objects').glob('*.o')),*[p for p in REF.glob('*.o') if p.name not in {'bios.o','sh2_interp.o','sh2_decoder.o','m68k.o'}]]
sources=[ROOT/'tests/saturn_startup_focus.cpp',ROOT/'src/saturn/session.cpp',ROOT/'src/saturn/backup_store.cpp',ROOT/'src/presentation_options.cpp',*[kit/'src'/n for n in ['menu.cpp','input.cpp','overlay_sdl.cpp']]]
exe=work/'focus-check';run=subprocess.run(['c++','-std=c++20',*flags,'-pthread',*map(str,sources+objects),'-Wl,--gc-sections','-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-L'+str(sdk/'lib'),'-l:libSDL3.so.0','-Wl,-rpath,'+str(sdk/'lib'),'-l:libsodium.so.23','-lm','-o',str(exe)],capture_output=True,text=True)
(work/'build.log').write_text(run.stdout+run.stderr)
if run.returncode:raise SystemExit(run.stderr[-5000:])
run=subprocess.run([str(exe),str(ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd'),str(work/'preferences')],env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},capture_output=True,text=True)
(ROOT/'evidence/saturn_startup_focus.log').write_text(run.stdout+run.stderr);rows=[json.loads(s) for s in run.stdout.splitlines() if s.startswith('{')]
if run.returncode or len(rows)!=1:raise SystemExit('Startup focus regression failed; see evidence/saturn_startup_focus.log')
(ROOT/'evidence/saturn_startup_focus.json').write_text(json.dumps(rows[0],indent=2)+'\n');print(json.dumps(rows[0],indent=2))
