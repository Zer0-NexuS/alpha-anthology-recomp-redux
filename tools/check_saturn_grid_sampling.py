#!/usr/bin/env python3
"""Check compiled SM5 texels continuously across adjoining 1:1 story-grid tiles."""
import hashlib,json,struct
from pathlib import Path
from trace_saturn_sm5 import Shader
ROOT=Path(__file__).resolve().parents[1]
shader=Shader((ROOT/'build/vkd3d-compiler/shaders/vdp1.asm').read_text());ram=bytearray(524288)
# Exact indexed checker pattern in the retained story-caption tile 0x74c00.
for y in range(16):ram[0x2000+y*8:0x2000+(y+1)*8]=bytes([0xf0 if y&1 else 0x0f])*8
cases=[]
for flip in [0,1,2,3]:
 regs=[0]*800;regs[270]=1;ops=[]
 for row in range(2):
  for col in range(2):
   x=64+col*16;y=176+row*16
   ops.extend([1,0,x,y,x+15,y,x+15,y+15,x,y+15,0x2000,16,16,0x7000,0x880,0,0,1,flip,511,223,0,0,511,223])
 resources=[struct.unpack('<131072I',ram),regs,ops,[v for _ in range(512) for v in (0,4)],[0,1,2,3]];uavs={i:[0]*262144 for i in range(2)};errors=[];samples=0
 for y in [0,1,14,15,16,17,30,31]:
  for x in range(32):
   actual,_=shader.run(resources,64+x,176+y,uavs=uavs);tx=15-x%16 if flip&1 else x%16;ty=15-y%16 if flip&2 else y%16;want=0x700f if (tx+ty)&1 else 0;samples+=1
   if actual[0]!=want:errors.append(dict(x=x,y=y,actual=actual[0],expected=want))
 cases.append(dict(flip=flip,samples=samples,differences=len(errors),first_differences=errors[:8]))
report=dict(passed=all(not c['differences'] for c in cases),cases=cases,samples=sum(c['samples'] for c in cases),windows_gpu_execution=False,scope='Compiled sprite bytecode versus exact indexed texels on both sides of horizontal and vertical 16-pixel joins',bytecode_sha256=hashlib.sha256((ROOT/'cache/saturn/shaders/vdp1.cso').read_bytes()).hexdigest())
(ROOT/'evidence/saturn_grid_sampling.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));raise SystemExit(0 if report['passed'] else 1)
