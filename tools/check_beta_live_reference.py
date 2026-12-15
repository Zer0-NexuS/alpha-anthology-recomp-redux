#!/usr/bin/env python3
"""Verify compiled composition against ordered developer graphics captures."""
from pathlib import Path
import hashlib,json
from trace_saturn_sm5 import Shader,capture
ROOT=Path(__file__).resolve().parents[1]
shader=Shader((ROOT/'build/vkd3d-compiler/shaders/vdp2.asm').read_text());cases=[]
for p in sorted((ROOT/'build/beta-live-reference').rglob('*.shader-input')):
 w,h,resources,pixels=capture(p,allow_reference=True);errors=[];count=0
 xs=[0,1,w//4,w//2,3*w//4,w-2,w-1];ys=[0,16,80,150,205,215,223] if 'meters' in p.parts else [24,80,150,210]
 for x in xs:
  for y in ys:
   rgba,_=shader.run(resources,x,y);got=tuple(round(max(0,min(1,v))*255)for v in rgba[:3]);pixel=pixels[y*w+x];want=((pixel>>16)&255,(pixel>>8)&255,pixel&255);count+=1
   if max(abs(a-b)for a,b in zip(got,want))>1:errors.append(dict(x=x,y=y,actual=got,expected=want))
 cases.append(dict(capture=str(p.relative_to(ROOT)),width=w,samples=count,differences=errors,capture_sha256=hashlib.sha256(p.read_bytes()).hexdigest()));print(p.name,w,len(errors),flush=True)
report=dict(passed=bool(cases)and all(not c['differences']for c in cases),cases=cases,player_geometry_and_draw_history=True,guest_state_resumed=False,windows_gpu_execution=False,scope='Original cold controller execution feeds actual production GPU command batches and draw-time materials into a separate test-only C raster history; composition uses literal HLSL and is sampled independently through compiled SM5 arithmetic. Never a player fallback or FPS measurement.')
(ROOT/'evidence/beta_ordered_graphics_reference.json').write_text(json.dumps(report,indent=2)+'\n');raise SystemExit(0 if report['passed']else 1)
