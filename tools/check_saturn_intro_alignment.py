#!/usr/bin/env python3
"""Verify original intro sprite group alignment and produce exact references."""
import argparse,subprocess,re,json,hashlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('captures',nargs='+',type=Path);a=p.parse_args();work=ROOT/'build/saturn_intro_alignment';work.mkdir(exist_ok=True);ref=Path('/tmp/alpha-saturn-reference');flags=['-I'+str(p) for p in [ref/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include',work]]
s=(ROOT/'src/saturn/shaders/vdp2.hlsl').read_text();s=s[s.index('bool2 equal'):];s=re.sub(r'\b(?:inout|out)\s+(bool|uint|int|float3)\s+(\w+)',r'\1& \2',s);s=re.sub(r'\[numthreads\([^\]]+\)\]','',s);s=s.replace('void main(uint3 gl_GlobalInvocationID : SV_DispatchThreadID)','void hlsl_compose(uint3 gl_GlobalInvocationID)').replace('int2(gl_GlobalInvocationID.xy)','int2(int(gl_GlobalInvocationID.r),int(gl_GlobalInvocationID.g))');(work/'composition_kernel.inc').write_text(s)
obj=work/'raster.o';subprocess.run(['cc','-std=gnu11','-O2','-ffunction-sections','-fdata-sections',*flags,'-c',str(ROOT/'src/saturn/canvas_raster.c'),'-o',str(obj)],check=True)
exe=work/'alignment-check';run=subprocess.run(['c++','-std=c++20','-O2',*flags,str(ROOT/'tests/saturn_intro_alignment.cpp'),*map(str,ref.glob('*.o')),str(obj),'-Wl,--gc-sections','-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-o',str(exe)],capture_output=True,text=True);(work/'compile.log').write_text(run.stdout+run.stderr)
if run.returncode:raise SystemExit(run.stderr[-4000:])
run=subprocess.run([str(exe),*map(str,a.captures)],capture_output=True,text=True);(work/'results.log').write_text(run.stdout+run.stderr);print(run.stdout+run.stderr);rows=[json.loads(l) for l in run.stdout.splitlines() if l.startswith('{')]
if len(rows)==1:
 report=rows[0];report['sources']={n:hashlib.sha256((ROOT/n).read_bytes()).hexdigest() for n in ['src/saturn/intro_layout.h','src/saturn/gpu_canvas.cpp','tests/saturn_intro_alignment.cpp']};(ROOT/'evidence/saturn_intro_alignment.json').write_text(json.dumps(report,indent=2)+'\n')
raise SystemExit(run.returncode)
