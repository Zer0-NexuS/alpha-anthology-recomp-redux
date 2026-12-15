#!/usr/bin/env python3
"""Audit all captured ISM wipe frames against original command geometry."""
from pathlib import Path
from fractions import Fraction
import hashlib,json,struct
ROOT=Path(__file__).resolve().parents[1]
def signed(x):return x if x<0x80000000 else x-0x100000000
def edge(value,origin,target):return target+round(Fraction(4*(value-origin),3))
roots=list((ROOT/'build/saturn_ism_transitions').glob('*.render'))
for style in ['X-selected','V-selected']:roots+=list((ROOT/'build/saturn_ism_transitions'/style).glob('*.render'))
cases=[];changed_cells=changed_polygons=logo_frames=0
for render in sorted(roots):
 p=render.with_suffix('');old=json.loads(Path(str(p)+'.before-512.ops.json').read_text());new=json.loads(Path(str(p)+'.wide-512.ops.json').read_text());assert len(old)==len(new)
 source=json.loads(Path(str(p)+'.wide-512.source.ops.json').read_text());params=struct.unpack('<1024I',Path(str(p)+'.v2').read_bytes()[8:4104]);ox,oy=signed(params[784]),signed(params[785])
 raw_flat=[o for o in source if o[0]==1 and not o[17] and o[13]==0x1ef and o[14]==0xc0]
 flat_index=0;changed=0
 for before,after in zip(old,new):
  a,b=before['words'],after['words'];raw=None
  if a[0]==1 and not a[17] and a[13]==0x1ef and a[14]==0xc0:raw=raw_flat[flat_index];flat_index+=1
  if a==b:continue
  assert a[:2]==b[:2] and a[10:]==b[10:],'Only decorative coordinates may change'
  expected=a.copy()
  if raw is not None:
   for n in range(0,8,2):
    expected[2+n]=edge(signed(raw[2+n])+ox,64,0)&0xffffffff
    expected[3+n]=edge(signed(raw[3+n])+oy,112,112)&0xffffffff
   changed_polygons+=1
  else:
   assert a[0]==1 and a[17] and a[11:13]==[16,16] and a[13]==0x1e0 and a[14]==0x880
   x0=edge(before['xy'][0],64,0);x1=edge(before['xy'][2]+1,64,0)-1;y0=edge(before['xy'][1],112,112);y1=edge(before['xy'][5]+1,112,112)-1
   expected[2:10]=[v&0xffffffff for v in [x0,y0,x1,y0,x1,y1,x0,y1]];changed_cells+=1
  assert expected==b,(str(p),before,after)
  changed+=1
 cells=[(a,b) for a,b in zip(old,new) if a['words'][0]==1 and a['words'][17] and a['size']==[16,16] and a['colr']==0x1e0]
 if cells:
  y0=min(v for a,b in cells for v in a['xy'][1::2]);y1=max(v for a,b in cells for v in a['xy'][1::2])
  if y1-y0+1<=128:
   assert all(a==b for a,b in cells),'The Alpha/Zero logo must retain its authored geometry';logo_frames+=1
  elif any(a!=b for a,b in cells):
   assert min(v for a,b in cells for v in b['xy'][::2])==0
   assert max(v for a,b in cells for v in b['xy'][::2])==511
   # Every shared source tile edge maps to one shared destination edge.
   lookup={(a['xy'][0],a['xy'][1]):b for a,b in cells}
   for a,b in cells:
    neighbor=lookup.get((a['xy'][0]+16,a['xy'][1]))
    if neighbor:assert b['xy'][2]+1==neighbor['xy'][0]
    neighbor=lookup.get((a['xy'][0],a['xy'][1]+16))
    if neighbor:assert b['xy'][5]+1==neighbor['xy'][1]
 for ext in ['ops.json','ppm']:assert Path(str(p)+'.before-384.'+ext).read_bytes()==Path(str(p)+'.wide-384.'+ext).read_bytes()
 if not changed:assert Path(str(p)+'.before-512.ppm').read_bytes()==Path(str(p)+'.wide-512.ppm').read_bytes()
 cases.append(dict(capture=str(p.relative_to(ROOT)),changed_decorative_commands=changed,all_other_commands_unchanged=True,normal_format_identical=True))
assert len(cases)>=60 and changed_cells>1200 and changed_polygons>100 and logo_frames>10
report=dict(passed=True,frames=len(cases),styles=['A-ISM','X-ISM','V-ISM'],changed_decorative_cells=changed_cells,changed_decorative_polygons=changed_polygons,logo_frames_preserved=logo_frames,uniform_decorative_scale='4/3 on both axes; shared rounded edges; authored portrait/logo/text geometry unchanged',windows_gpu_execution=False,cases=cases,sources={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in [ROOT/'src/saturn/transition_layout.h',ROOT/'src/saturn/gpu_canvas.cpp',ROOT/'tests/saturn_scene_native_replay.cpp',Path(__file__)]})
(ROOT/'evidence/saturn_transition_layout.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
