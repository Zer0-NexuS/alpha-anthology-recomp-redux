#!/usr/bin/env python3
"""Check the full background shader against live game inputs, developer only."""
import argparse,json,re,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('snapshots',type=Path,nargs='+');a=p.parse_args()
for snapshot in a.snapshots:
 if not snapshot.is_file() or snapshot.stat().st_size>4*1024*1024:p.error('Missing or oversized capture: '+str(snapshot))
work=ROOT/'build/saturn_background_probe';work.mkdir(exist_ok=True)
s=(ROOT/'src/saturn/shaders/vdp2.hlsl').read_text();s=s[s.index('bool2 equal'):]
s=re.sub(r'\b(?:inout|out)\s+(bool|uint|int|float3)\s+(\w+)',r'\1& \2',s)
s=re.sub(r'\[numthreads\([^\]]+\)\]','',s)
s=s.replace('void main(uint3 gl_GlobalInvocationID : SV_DispatchThreadID)','void hlsl_compose(uint3 gl_GlobalInvocationID)')
s=s.replace('int2(gl_GlobalInvocationID.xy)','int2(int(gl_GlobalInvocationID.r),int(gl_GlobalInvocationID.g))')
(work/'composition_kernel.inc').write_text(s)
inc=[Path('/tmp/alpha-saturn-reference/include'),ROOT/'third_party/SaturnRecomp/runner/include',work]
exe=work/'composition-check'
run=subprocess.run(['c++','-std=c++20','-O2',*['-I'+str(i) for i in inc],str(ROOT/'tests/saturn_composition_shader.cpp'),'/tmp/alpha-saturn-reference/vdp2.o','-Wl,--gc-sections','-o',str(exe)],capture_output=True,text=True)
(work/'compile.log').write_text(run.stdout+run.stderr)
if run.returncode:raise SystemExit(run.stderr[-7000:])
run=subprocess.run([str(exe),*map(str,a.snapshots)],capture_output=True,text=True);(ROOT/'evidence/saturn_live_composition_shader.log').write_text(run.stdout+run.stderr);print(run.stdout+run.stderr)
rows=[json.loads(l) for l in run.stdout.splitlines() if l.startswith('{')]
if len(rows)==1:(ROOT/'evidence/saturn_live_composition_shader.json').write_text(json.dumps(rows[0],indent=2)+'\n')
raise SystemExit(run.returncode)
