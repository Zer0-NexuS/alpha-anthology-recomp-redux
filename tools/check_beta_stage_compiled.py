#!/usr/bin/env python3
"""Check compiled SM5 stage coverage against retained developer shader inputs."""
from pathlib import Path
import hashlib,json
from trace_saturn_sm5 import Shader,capture
ROOT=Path(__file__).resolve().parents[1]
shader=Shader((ROOT/'build/vkd3d-compiler/shaders/vdp2.asm').read_text())
cases=[]
for stage in ['dan','rose']:
 for width in [384,512]:
  path=ROOT/f'build/beta-gap-trials/{stage}/field-4900.compiled-proof-{width}.shader-input'
  w,h,resources,pixels=capture(path,allow_reference=True);errors=[];count=0
  for x in sorted({0,1,5,w//8,w//2,w-6,w-2,w-1}):
   for y in [24,80,150,210]:
    rgba,_=shader.run(resources,x,y);got=tuple(round(max(0,min(1,v))*255) for v in rgba[:3]);p=pixels[y*w+x];want=((p>>16)&255,(p>>8)&255,p&255);count+=1
    if max(abs(a-b) for a,b in zip(got,want))>1:errors.append(dict(x=x,y=y,actual=got,expected=want))
  cases.append(dict(stage=stage,width=width,samples=count,differences=errors,capture_sha256=hashlib.sha256(path.read_bytes()).hexdigest()));print(json.dumps({k:v for k,v in cases[-1].items() if k!='differences'}),flush=True)
report=dict(passed=all(not c['differences'] for c in cases),cases=cases,shader_sha256=hashlib.sha256((ROOT/'cache/saturn/shaders/vdp2.cso').read_bytes()).hexdigest(),windows_gpu_execution=False,scope='Compiled SM5 arithmetic versus literal HLSL on original graphics-resource captures, 4:3 and 16:9')
(ROOT/'evidence/beta_stage_compiled.json').write_text(json.dumps(report,indent=2)+'\n')
raise SystemExit(0 if report['passed'] else 1)
