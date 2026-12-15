#!/usr/bin/env python3
"""Profile current native CPUs plus per-field composition, excluding SDL/GPU."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
from build_saturn_desktop import ROOT,REF,MAIN,SOUND
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build-only',action='store_true');p.add_argument('--label',default='baseline');a=p.parse_args()
 work=ROOT/'build/saturn_performance';work.mkdir(exist_ok=True);exe=work/'native-profile'
 inc=[REF/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include',ROOT/'cache/validation-sdk/include']
 objects=[*sorted((MAIN/'objects').glob('*.o')),*sorted((SOUND/'objects').glob('*.o')),*[f for f in REF.glob('*.o') if f.name not in {'bios.o','sh2_interp.o','sh2_decoder.o','m68k.o'}],Path('/tmp/alpha-saturn-canvas/canvas_composite.o')]
 sources=[ROOT/'tests/saturn_native_performance.c',*[ROOT/'src/saturn'/n for n in ['runtime.c','canvas.c','canvas_raster.c']]]
 subprocess.run(['cc','-std=gnu11','-O2','-pg','-DALPHA_SATURN_DIAGNOSTICS',*['-I'+str(i) for i in inc],*map(str,sources+objects),'-Wl,--gc-sections','-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-l:libsodium.so.23','-lm','-o',str(exe)],check=True)
 if a.build_only:return
 fields=1;events=[];previous=[0,0]
 for line in (ROOT/'tests/saturn_native_startup_to_arcade.seq').read_text().splitlines():
  n,p1,p2=line.split();pads=[int(p1,16),int(p2,16)]
  if pads!=previous:events.append(f'{fields*478660-70980} {pads[0]:04x} {pads[1]:04x}')
  previous=pads;fields+=int(n)
 sequence=work/'inputs.txt';sequence.write_text('\n'.join(events)+'\n');stop=fields*478660-70980
 env=os.environ.copy();env['GMON_OUT_PREFIX']=str(work/(a.label+'.gmon'))
 # A four-CPU affinity is a reproducibility bound, not a claim that these
 # virtual host CPUs represent the user's low-spec Windows system.
 affinity=sorted(os.sched_getaffinity(0))[:4]
 def constrain():os.sched_setaffinity(0,affinity)
 run=subprocess.run([str(exe),str(ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd'),str(sequence),str(stop),str(work/(a.label+'.png'))],capture_output=True,text=True,env=env,preexec_fn=constrain)
 (ROOT/f'evidence/saturn_performance_{a.label}.log').write_text(run.stdout+run.stderr)
 reports=[json.loads(s) for s in run.stdout.splitlines() if s.startswith('{')]
 if run.returncode or len(reports)!=1:raise SystemExit('Native profile failed; inspect its retained log')
 report=reports[0];expected=json.loads((ROOT/'evidence/saturn_bios_free_desktop_arcade.json').read_text())
 if report['canvas_sha256']!=expected['canvas_sha256']:raise SystemExit('Profile sequence differs from the verified desktop')
 report.update(binary_sha256=sha(exe),cpu_affinity=affinity,scope='Validation-host native step/composition/audio costs; SDL presentation and GPU driver excluded; not Windows FPS or low-spec acceptance',windows_verified=False)
 from summarize_saturn_profile import summarize
 histograms=list(work.glob(a.label+'.gmon.*'))
 if len(histograms)!=1:raise SystemExit('Expected one statistical profile; use a new label per run')
 profile=summarize(exe,histograms[0]);(ROOT/f'evidence/saturn_performance_{a.label}_samples.json').write_text(json.dumps(profile,indent=2)+'\n')
 (ROOT/f'evidence/saturn_performance_{a.label}.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
