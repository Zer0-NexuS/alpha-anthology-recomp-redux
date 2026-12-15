#!/usr/bin/env python3
"""Verify and preview one title scene at a time using original render inputs."""
import argparse,json,re,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('captures',nargs='+',type=Path);p.add_argument('--preview',action='store_true');a=p.parse_args()
work=ROOT/'build/saturn_scene_expansion';work.mkdir(exist_ok=True)
s=(ROOT/'src/saturn/shaders/vdp2.hlsl').read_text();s=s[s.index('bool2 equal'):];s=re.sub(r'\b(?:inout|out)\s+(bool|uint|int|float3)\s+(\w+)',r'\1& \2',s);s=re.sub(r'\[numthreads\([^\]]+\)\]','',s);s=s.replace('[loop]','');s=s.replace('void main(uint3 gl_GlobalInvocationID : SV_DispatchThreadID)','void hlsl_compose(uint3 gl_GlobalInvocationID)').replace('int2(gl_GlobalInvocationID.xy)','int2(int(gl_GlobalInvocationID.r),int(gl_GlobalInvocationID.g))');(work/'composition_kernel.inc').write_text(s)
ref=Path('/tmp/alpha-saturn-reference');inc=[ref/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include',work]
exe=work/'scene-shader';objects=list(ref.glob('*.o'))
run=subprocess.run(['c++','-std=c++20','-O2',*['-I'+str(i) for i in inc],str(ROOT/'tests/saturn_scene_shader.cpp'),*map(str,objects),'/tmp/alpha-saturn-canvas/canvas_composite.o','-Wl,--gc-sections','-L'+str(ROOT/'build/tools'),'-lalpha_chd','-l:libsodium.so.23','-Wl,-rpath,'+str(ROOT/'build/tools'),'-o',str(exe)],capture_output=True,text=True);(work/'scene-compile.out').write_text(run.stdout+run.stderr)
if run.returncode:raise SystemExit(run.stderr[-4500:])
run=subprocess.run([str(exe),*(['--preview'] if a.preview else []),*map(str,a.captures)],capture_output=True,text=True);print(run.stdout+run.stderr)
if a.preview:raise SystemExit(run.returncode)
(ROOT/'evidence/saturn_title_layout_shader.log').write_text(run.stdout+run.stderr)
rows=[json.loads(l) for l in run.stdout.splitlines() if l.startswith('{')]
if len(rows)==1:(ROOT/'evidence/saturn_title_layout_shader.json').write_text(json.dumps(rows[0],indent=2)+'\n')
raise SystemExit(run.returncode)
