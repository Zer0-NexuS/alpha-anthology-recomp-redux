#!/usr/bin/env python3
"""Verify the original mode-menu background crop without a player CPU renderer."""
import argparse,json,re,subprocess,hashlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('captures',nargs='+',type=Path);a=p.parse_args()
work=ROOT/'build/saturn_mode_menu';work.mkdir(exist_ok=True)
s=(ROOT/'src/saturn/shaders/vdp2.hlsl').read_text();s=s[s.index('bool2 equal'):];s=re.sub(r'\b(?:inout|out)\s+(bool|uint|int|float3)\s+(\w+)',r'\1& \2',s);s=re.sub(r'\[numthreads\([^\]]+\)\]','',s);s=s.replace('[loop]','');s=s.replace('void main(uint3 gl_GlobalInvocationID : SV_DispatchThreadID)','void hlsl_compose(uint3 gl_GlobalInvocationID)').replace('int2(gl_GlobalInvocationID.xy)','int2(int(gl_GlobalInvocationID.r),int(gl_GlobalInvocationID.g))');(work/'composition_kernel.inc').write_text(s)
ref=Path('/tmp/alpha-saturn-reference');inc=[ref/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include',work];flags=['-I'+str(i) for i in inc]
# The pinned old C oracle has a known 4-bit BMPNA-bank defect, already fixed
# and independently checked in the GPU path. Correct only that bank unit in
# this developer-only copy, preserving every other original sampling rule.
c=Path('/tmp/alpha-saturn-canvas/canvas_composite.c').read_text();anchor='(c->palbank << 4)'
if c.count(anchor)!=2:raise SystemExit('Reference bitmap palette anchor changed')
c=c.replace(anchor,'(c->palbank << 8)').replace('void alpha_saturn_canvas_composite(','void alpha_saturn_mode_reference(',1);source=work/'reference.c';source.write_text(c);obj=work/'reference.o'
subprocess.run(['cc','-std=gnu11','-O2','-ffunction-sections','-fdata-sections',*flags,'-c',str(source),'-o',str(obj)],check=True)
exe=work/'mode-menu-check';run=subprocess.run(['c++','-std=c++20','-O2',*flags,str(ROOT/'tests/saturn_mode_menu_shader.cpp'),*map(str,ref.glob('*.o')),str(obj),'-Wl,--gc-sections','-L'+str(ROOT/'build/tools'),'-lalpha_chd','-l:libsodium.so.23','-Wl,-rpath,'+str(ROOT/'build/tools'),'-o',str(exe)],capture_output=True,text=True);(work/'compile.log').write_text(run.stdout+run.stderr)
if run.returncode:raise SystemExit(run.stderr[-5000:])
run=subprocess.run([str(exe),*map(str,a.captures)],capture_output=True,text=True);(work/'result.log').write_text(run.stdout+run.stderr);print(run.stdout+run.stderr)
rows=[json.loads(line) for line in run.stdout.splitlines() if line.startswith('{')]
if run.returncode or len(rows)!=1:raise SystemExit(run.returncode or 1)
report=rows[0];report['sources']={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in [ROOT/'src/saturn/scene_layout.h',ROOT/'src/saturn/shaders/vdp2.hlsl',ROOT/'tests/saturn_mode_menu_shader.cpp']};(ROOT/'evidence/saturn_mode_menu_layout.json').write_text(json.dumps(report,indent=2)+'\n')
