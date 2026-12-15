#!/usr/bin/env python3
"""Verify full-width announcement ribbons preserve every existing command."""
from pathlib import Path
import json,hashlib
from PIL import Image,ImageChops
ROOT=Path(__file__).resolve().parents[1]
cases=[]
for relative,expected in [('build/saturn_ready/field-2360',16),('build/saturn_ready/japanese/field-2360',16),('build/saturn_match_flow/field-7000',4)]:
 p=ROOT/relative;old=json.loads(Path(str(p)+'.inspect-512.ops.json').read_text());new=json.loads(Path(str(p)+'.ribbons-512.ops.json').read_text())
 extra=[o for o in new if o['words'][18]>>20&15==12];kept=[o for o in new if o not in extra]
 assert old==kept and len(extra)==expected
 for o in extra:
  assert o['size']==[16,16] and o['xy'][2]-o['xy'][0]==15 and o['xy'][5]-o['xy'][1]==15
  assert o['xy'][2]<64 or o['xy'][0]>=448
  assert 0x9080<=o['chr']<=0x9180 or 0x9700<=o['chr']<=0x9980
  source=next(x for x in old if x['chr']==o['chr'] and x['colr']==o['colr'] and x['xy'][1]==o['xy'][1])
  a=source['words'].copy();delta=o['xy'][0]-source['xy'][0]
  for i in [2,4,6,8]:a[i]=(a[i]+delta)&0xffffffff
  a[18]|=12<<20;assert a==o['words']
 before=Image.open(str(p)+'.inspect-512.ppm');after=Image.open(str(p)+'.ribbons-512.ppm')
 assert ImageChops.difference(before.crop((64,0,448,224)),after.crop((64,0,448,224))).getbbox() is None
 assert Path(str(p)+'.inspect-384.ops.json').read_bytes()==Path(str(p)+'.ribbons-384.ops.json').read_bytes()
 assert Path(str(p)+'.inspect-384.ppm').read_bytes()==Path(str(p)+'.ribbons-384.ppm').read_bytes()
 cases.append(dict(capture=relative,added_cells=expected,original_commands_unchanged=True,central_pixels_unchanged=True,normal_format_identical=True))
report=dict(passed=True,cases=cases,windows_gpu_execution=False,scope='FIGHT and KNOCKOUT horizontal strips; other announcement elements remain separate tasking.',sources={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in [ROOT/'src/saturn/round_layout.h',ROOT/'src/saturn/gpu_canvas.cpp',Path(__file__)]})
(ROOT/'evidence/saturn_round_ribbons.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
