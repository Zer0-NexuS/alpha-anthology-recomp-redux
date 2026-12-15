#!/usr/bin/env python3
"""Check native worker/GPU queue ownership without generating a GPU image."""
from pathlib import Path
import subprocess,json,argparse,os
from build_saturn_desktop import ROOT,REF,MAIN,SOUND
parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--aot',action='store_true');parser.add_argument('--paced',action='store_true');args_in=parser.parse_args();mednafen=not args_in.aot
work=ROOT/('build/saturn_gpu_stream_mednafen_gpu' if mednafen else 'build/saturn_gpu_stream_gpu')
inc=[REF/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include',ROOT/'tools',ROOT/'cache/validation-sdk/include']
objects=[*[work/n for n in ['runtime.o','viewport.o','native_word_format.o','bus_gpu.o','vdp1_gpu.o','vdp2_geometry.o']],*([ROOT/'build/saturn_mednafen/mednafen_cpu.o'] if mednafen else sorted((MAIN/'objects').glob('*.o'))),*sorted((SOUND/'objects').glob('*.o')),*[p for p in REF.glob('*.o') if p.name not in {'bios.o','sh2_interp.o','sh2_decoder.o','m68k.o','bus.o','viewport.o','vdp1.o','vdp2.o','debugview.o','png.o'}]]
args=['c++','-std=c++20','-O2','-pthread','-DALPHA_SATURN_D3D11',*(['-DALPHA_SATURN_MEDNAFEN'] if mednafen else []),*['-I'+str(i) for i in inc],str(ROOT/'tests/saturn_gpu_session.cpp'),*[str(ROOT/'src/saturn'/n) for n in ['session.cpp','backup_store.cpp','gpu_canvas.cpp']],*map(str,objects),'-Wl,--gc-sections','-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-l:libsodium.so.23','-lm','-o',str(work/'session-check')]
run=subprocess.run(args,capture_output=True,text=True);(work/'session-build.log').write_text(run.stdout+run.stderr)
if run.returncode:raise SystemExit(run.stderr[-4000:])
affinity=sorted(os.sched_getaffinity(0))[:4]
def constrain():os.sched_setaffinity(0,affinity)
run=subprocess.run([str(work/'session-check'),str(ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd'),str(work/'session-test.bup'),*(['paced']if args_in.paced else [])],capture_output=True,text=True,preexec_fn=constrain)
label='saturn_mednafen_gpu_session' if mednafen else 'saturn_gpu_session'
if args_in.paced:label+='_paced'
(ROOT/f'evidence/{label}.log').write_text(run.stdout+run.stderr);rows=[json.loads(s) for s in run.stdout.splitlines() if s.startswith('{')]
if run.returncode or len(rows)!=1:raise SystemExit('GPU session queue check failed; inspect evidence/saturn_gpu_session.log')
rows[0]['cpu_affinity']=affinity
(ROOT/f'evidence/{label}.json').write_text(json.dumps(rows[0],indent=2)+'\n');print(json.dumps(rows[0],indent=2))
