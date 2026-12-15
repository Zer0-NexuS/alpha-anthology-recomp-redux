#!/usr/bin/env python3
"""Check pure VS frames; the outgoing wipe has its own transition audit."""
from pathlib import Path
import hashlib,json
from PIL import Image,ImageChops
ROOT=Path(__file__).resolve().parents[1]
cases=[]
for relative in ['build/saturn_transition/field-1800','build/saturn_transition/field-1900','build/saturn_transition/japanese/field-1800']:
 p=ROOT/relative
 before=json.loads(Path(str(p)+'.inspect-512.ops.json').read_text());after=json.loads(Path(str(p)+'.versus-512.ops.json').read_text())
 extra=[o for o in after if o['chr']==0x48a80 and (o['xy'][0]<64 or o['xy'][0]>=448)]
 assert len(extra)==8
 kept=[o for o in after if o not in extra];assert len(kept)==len(before)
 shifted=[0,0];unchanged=0;art=[[],[]]
 for old,new in zip(before,kept):
  a=old['words'];b=new['words']
  if a==b:unchanged+=1;continue
  delta=new['xy'][0]-old['xy'][0];assert delta in [-64,64];side=int(delta>0)
  expected=a.copy()
  for i in [2,4,6,8]:expected[i]=(expected[i]+delta)&0xffffffff
  assert expected==b;shifted[side]+=1
  if 0x7000<=old['colr']<=0x7070:art[side].append(new)
 for side,group in enumerate(art):
  lo=min(x for o in group for x in o['xy'][::2]);hi=max(x for o in group for x in o['xy'][::2])
  assert (lo,hi)==((0,127) if side==0 else (384,511))
 assert min(shifted)>100
 # The extended backing repeats a constant-index row, preserving the join.
 original=Image.open(str(p)+'.inspect-512.ppm').convert('RGB');current=Image.open(str(p)+'.versus-512.ppm').convert('RGB')
 # Rows 0..2 of the bar cell are transparent; compare its 13 opaque rows
 # outside names/ISM text and before the transition polygons cover it.
 if not relative.endswith('field-2000'):
  for y in range(203,216):
   for x in list(range(0,32))+list(range(480,512)):
    assert current.getpixel((x,y))==original.getpixel((64 if x<64 else 447,y))
 for width in [384]:
  assert Path(str(p)+f'.inspect-{width}.ops.json').read_bytes()==Path(str(p)+f'.versus-{width}.ops.json').read_bytes()
  assert ImageChops.difference(Image.open(str(p)+f'.inspect-{width}.ppm'),Image.open(str(p)+f'.versus-{width}.ppm')).getbbox() is None
 cases.append(dict(capture=relative,shifted_commands=shifted,unchanged_commands=unchanged,added_bar_cells=len(extra),portrait_width=128,original_format_identical=True))
isolation=[]
for relative,suffix in [('build/saturn_translation/english/field-900','.select'),('build/saturn_character_select/player2/field-900','.select'),('build/saturn_scene_expansion/select/field-900','.select'),('build/saturn_translation/english/field-1200','.story'),('build/saturn_story/japanese/field-1280','.story'),('build/saturn_transition/field-2120','.inspect')]:
 p=ROOT/relative
 for width in [512,384]:
  for ext in ['ops.json','ppm']:
   assert Path(str(p)+f'{suffix}-{width}.{ext}').read_bytes()==Path(str(p)+f'.versus-{width}.{ext}').read_bytes(),(relative,width,ext)
  isolation.append(dict(capture=relative,width=width,commands_and_pixels_identical=True))
report=dict(passed=True,cases=cases,unrelated_scene_isolation=isolation,windows_gpu_execution=False,sources={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in [ROOT/'src/saturn/versus_layout.h',ROOT/'src/saturn/gpu_canvas.cpp',Path(__file__)]})
(ROOT/'evidence/saturn_versus_layout.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
