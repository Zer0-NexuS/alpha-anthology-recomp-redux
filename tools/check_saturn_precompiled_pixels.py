#!/usr/bin/env python3
"""Evaluate saved native SM5 math; never a Windows GPU execution claim."""
from pathlib import Path
import hashlib,json
from PIL import Image
from trace_saturn_sm5 import Shader,capture
ROOT=Path(__file__).resolve().parents[1]
assembly=ROOT/'build/vkd3d-compiler/shaders/vdp2.asm';shader=Shader(assembly.read_text())
paths=[ROOT.parent/'upload'/f'saturn-gpu-field-{n}.agpu' for n in [600,800]]+[ROOT/f'build/saturn_scene_expansion/title/field-{n}.shader-input' for n in [2100,2200,2300]]
paths += [ROOT/f'build/saturn_scene_expansion/select/field-{n}.mode-shader-input' for n in [600,700,800]]
paths += [ROOT/'build/saturn_intro_zoom/field-1800.kanji-shader-input']
cases=[]
for path in paths:
 reference=path.suffix in ['.shader-input','.mode-shader-input','.kanji-shader-input'];width,height,resources,pixels=capture(path,allow_reference=reference);expected=None if reference else Image.open(str(path)+'.hlsl.ppm').convert('RGB');errors=[];samples=0
 for x in [0,32,64,80,100,160,250,320,400,450,480,511]:
  for y in [0,24,64,100,150,200,223]:
   rgba,_=shader.run(resources,x,y);got=tuple(round(max(0,min(1,v))*255) for v in rgba[:3]);p=pixels[y*width+x];want=((p>>16)&255,(p>>8)&255,p&255) if reference else expected.getpixel((x,y));samples+=1
   if max(abs(a-b) for a,b in zip(got,want))>1:errors.append(dict(x=x,y=y,got=got,want=want))
 cases.append(dict(path=path.name,reference_inputs=reference,samples=samples,differences_above_one=len(errors),first_differences=errors[:4]))
r=dict(passed=all(not c['differences_above_one'] for c in cases),compiler='vkd3d 2.2',native_shader_model='cs_5_0',cases=cases,pixel_samples=sum(c['samples'] for c in cases),bytecode_sha256=hashlib.sha256((ROOT/'cache/saturn/shaders/vdp2.cso').read_bytes()).hexdigest(),windows_gpu_execution=False,scope='Scoped compiled SM5 arithmetic versus literal HLSL; two actual owner buffer sets, three independent title fixtures and three mode-menu bitmap fixtures')
(ROOT/'evidence/saturn_precompiled_pixels.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2));raise SystemExit(0 if r['passed'] else 1)
