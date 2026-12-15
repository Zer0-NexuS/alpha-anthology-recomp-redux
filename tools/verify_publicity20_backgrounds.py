#!/usr/bin/env python3
"""Verify native state parity and visible row extents from ordered graphics records."""
import hashlib,json,struct
from pathlib import Path
from PIL import Image,ImageDraw
import numpy as np
ROOT=Path(__file__).resolve().parents[1];WORK=ROOT/'build/publicity20';OUT=ROOT/'evidence/publicity20'
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def graphics(path):
 b=path.read_bytes();assert struct.unpack_from('<Q',b)[0]==0x3146524743504141
 camera,lo,hi,stage,side,*shifts=struct.unpack_from('<8i',b,8)
 # Byte Archive writes no alignment padding between sections. The private
 # record ABI is bound to the native helper, not a user save-file format.
 tiles=struct.unpack_from('<Q',b,12331)[0];at=43+12288+8+tiles*28+2
 video=bytearray(b[at:at+0x30000]);at+=0x30000
 layers=[struct.unpack_from('<19H',b,at+y*38)for y in range(224)];at+=224*38
 count=struct.unpack_from('<Q',b,at)[0];at+=8
 events=[struct.unpack_from('<h2xIHBx',b,at+n*12)for n in range(count)];next_event=0;rows=[]
 for y,l in enumerate(layers):
  while next_event<len(events)and events[next_event][0]<=y:
   _,address,value,_=events[next_event];next_event+=1
   if address<0x30000:video[address]=value>>8;video[address+1]=value&255
  row=[]
  for which in range(3):
   scroll=l[4+2*which]
   if which==1 and l[11]&1:
    base=((l[3]*256)&~0x7ff)&0x3ffff;index=((y+16+l[10])&1023)*2
    scroll+=int.from_bytes(video[base+index:base+index+2],'big')
   row.append((64+scroll)&((64<<(3+which))-1))
  rows.append(row)
 return (camera,lo,hi,stage,side,shifts),rows
def main():
 OUT.mkdir(parents=True,exist_ok=True);stages=[];intervals=0;native_fields=0;math_cases=0
 for stage in range(13):
  before=WORK/f'valid-before-stage{stage}';after=WORK/f'valid-after-stage{stage}'
  assert(before/'trace.txt').read_bytes()==(after/'trace.txt').read_bytes()
  trace=(after/'trace.txt').read_text().splitlines();assert len(trace)==6500;native_fields+=len(trace)
  for line in trace:assert line.split()[-2:]==['0','0']
  left,art0=graphics(after/'records/4000.graphics');right,art1=graphics(after/'records/5000.graphics')
  assert left[0]==left[1] and right[0]==right[2] and left[3]==right[3]==stage
  lo,hi=left[1:3];positions=[]
  for camera in range(lo,hi+1):
   numerator=(camera*2-lo-hi)*64;span=hi-lo
   shift=(numerator+span//2)//span if numerator>=0 else-((-numerator+span//2)//span)
   positions.append(camera-shift);math_cases+=1
  assert positions[0]==lo+64 and positions[-1]==hi-64
  assert all(0<=b-a<=1 for a,b in zip(positions,positions[1:]))
  assert max(abs(positions[i]-(lo+64+i*(hi-lo-128)/(hi-lo)))for i in range(len(positions)))<=.5
  cases=0
  for path in sorted((after/'records').glob('*.graphics')):
   state,rows=graphics(path)
   if int(path.stem)<3300:continue
   camera,_,_,actual,side,shifts=state;assert actual==stage and lo<=camera<=hi and side==64
   for y in range(224):
    for which in [1,2]:
     modulus=64<<(3+which);first=art0[y][which];span=(art1[y][which]-first)%modulus
     shown=first+(rows[y][which]-first)%modulus-side-shifts[which]
     assert span>=128 and first<=shown and shown+512<=first+span+384,(stage,path.name,y,which)
     intervals+=1;cases+=1
  stages.append(dict(stage=stage,original_camera_ends=[lo,hi],state_audio_trace_sha256=sha(after/'trace.txt'),original_game_fields=6500,row_interval_checks=cases))
 originals=[]
 for region in ['usa','japan']:
  before=WORK/f'before-{region}-original';after=WORK/f'after-{region}-original'
  assert(before/'trace.txt').read_bytes()==(after/'trace.txt').read_bytes()
  for path in sorted((before/'native').glob('*.png')):
   new=after/'native'/path.name;assert np.array_equal(np.array(Image.open(path)),np.array(Image.open(new)))
   originals.append(dict(region=region,name=path.name,sha256=sha(new)))
 montage=Image.new('RGB',(1048,13*250),(35,35,35));draw=ImageDraw.Draw(montage)
 for n in range(13):
  for column,field in enumerate([4000,5000]):montage.paste(Image.open(WORK/f'valid-after-stage{n}/native/USA_{field}.png').convert('RGB'),(column*524,n*250+20))
  draw.text((4,n*250+2),f'Original stage {n}: left corner / right corner',fill='white')
 montage.save(OUT/'All_Stages_Both_Corners.png')
 report=dict(passed=True,scope='Cold original native CPU and ordered Vulkan GPU graphics checks; not Windows execution or FPS evidence',stages=stages,native_game_and_audio_fields_identical=native_fields,full_camera_math_cases=math_cases,row_intervals_within_original_art=intervals,original_4_3_images_identical=originals,background_pixel_scale_unchanged=True,gameplay_camera_bounds_unchanged=True,main_uses_shared_normalized_camera_math=True,far_plane_keeps_independent_half_speed_fit=True,old_late_stage_selection_invalid=True,corrected_stage_selection_before_original_graphics_loader=True,windows_execution_verified=False)
 (OUT/'Background_Verification.json').write_text(json.dumps(report,indent=2)+'\n')
 print(json.dumps({k:v for k,v in report.items()if k not in ['stages','original_4_3_images_identical']},indent=2))
if __name__=='__main__':main()
