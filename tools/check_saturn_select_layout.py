#!/usr/bin/env python3
"""Verify only captured portraits move and missing banner cells are appended."""
from pathlib import Path
from PIL import Image,ImageChops
import hashlib,json
ROOT=Path(__file__).resolve().parents[1]
paths=['build/saturn_translation/english/field-900','build/saturn_character_select/player2/field-900','build/saturn_scene_expansion/select/field-900']
cases=[]
for relative in paths:
 p=ROOT/relative;before=json.loads(Path(str(p)+'.before-512.ops.json').read_text());after=json.loads(Path(str(p)+'.select-512.ops.json').read_text());extra=[o for o in after if o['words'][18]>>20&15==12];kept=[o for o in after if o not in extra];assert len(kept)==len(before);moved=[0,0];untouched=0;banner_rows_moved=0
 deltas={}
 for role in [14,15]:
  group=[old for old,new in zip(before,kept) if new['words'][18]>>20&15==role]
  if group:deltas[role]=-min(x for o in group for x in o['xy'][0::2]) if role==14 else 511-max(x for o in group for x in o['xy'][0::2])
 for old,new in zip(before,kept):
  a=old['words'];b=new['words'];role=b[18]>>20&15
  if role in [14,15]:
   expected=a.copy();delta=deltas[role]
   for i in [2,4,6,8]:expected[i]=(expected[i]+delta)&0xffffffff
   expected[18]|=role<<20;assert expected==b;moved[role-14]+=1
  elif a[0]==1 and a[17] and a[11:13]==[16,16] and a[13]==0x51d0 and 0x2c880<=a[10]<=0x2e080:
   expected=a.copy();target=0 if a[10]>=0x2d700 else 208;dy=target-old['xy'][1]
   for i in [3,5,7,9]:expected[i]=(expected[i]+dy)&0xffffffff
   assert expected==b;banner_rows_moved+=1
  else:assert a==b;untouched+=1
 assert sum(moved)==101 and len(extra)==14 and banner_rows_moved in [49,50]
 for role in deltas:
  group=[o for o in kept if o['words'][18]>>20&15==role];lo=min(x for o in group for x in o['xy'][0::2]);hi=max(x for o in group for x in o['xy'][0::2]);assert hi-lo+1==128 and lo>=0 and hi<=511;assert lo==0 if role==14 else hi==511
 rows={o['xy'][1] for o in extra};assert rows=={0,208}
 for y in rows:
  band=[o for o in extra if o['xy'][1]==y];assert min(o['xy'][0] for o in band)<=0 and max(o['xy'][2] for o in band)>=511
  for o in band:assert o['size']==[16,16] and o['xy'][2]-o['xy'][0]==15 and o['xy'][5]-o['xy'][1]==15
 normal_before=json.loads(Path(str(p)+'.before-384.ops.json').read_text());normal_after=json.loads(Path(str(p)+'.select-384.ops.json').read_text());assert normal_before==normal_after
 assert ImageChops.difference(Image.open(str(p)+'.before-384.ppm'),Image.open(str(p)+'.select-384.ppm')).getbbox() is None
 cases.append(dict(capture=relative,portraits_moved=moved,unchanged_other_commands=untouched,added_banner_cells=len(extra),complete_banner_cells=banner_rows_moved+len(extra),portrait_art_width_preserved=128,portrait_offsets=deltas,normal_format_identical=True))
story=ROOT/'build/saturn_translation/english/field-1200'
for width in [384,512]:assert ImageChops.difference(Image.open(str(story)+f'.story-{width}.ppm'),Image.open(str(story)+f'.select-{width}.ppm')).getbbox() is None
report=dict(passed=True,cases=cases,story_unchanged=True,background_zoom_added=False,windows_gpu_execution=False,sources={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in [ROOT/'src/saturn/select_layout.h',ROOT/'src/saturn/gpu_canvas.cpp']})
(ROOT/'evidence/saturn_select_layout.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
