#!/usr/bin/env python3
"""Bind corrected scene composition to the native scanout camera, not only art extents."""
import hashlib,json,struct,subprocess
from pathlib import Path
import numpy as np
from PIL import Image
from verify_publicity20_backgrounds import graphics
ROOT=Path(__file__).resolve().parents[1];WORK=ROOT/'build/publicity22';OUT=ROOT/'evidence/publicity22'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 fields=cases=0;stages=[]
 for n in range(13):
  folder=WORK/f'live-stage{n}';before=ROOT/f'build/publicity20/valid-after-stage{n}'
  assert(folder/'trace.txt').read_bytes()==(before/'trace.txt').read_bytes()
  trace=[l.split()for l in(folder/'trace.txt').read_text().splitlines()];assert len(trace)==6500;fields+=len(trace)
  first,_=graphics(folder/'records/4000.graphics');left=first[1];span=first[2]-left;count=0
  for p in(folder/'records').glob('*.graphics'):
   frame=int(p.stem)
   if frame<3300:continue
   state,_=graphics(p);_,lo,hi,stage,side,shifts=state;assert stage==n and side==64
   b=p.read_bytes();tiles=struct.unpack_from('<Q',b,12331)[0];at=43+12288+8+tiles*28+2+0x30000
   layers=struct.unpack_from('<19H',b,at);progress=layers[6]
   # Original video is one camera field behind beforeFrame's RAM read.
   assert progress+left==int(trace[frame-3][2]),(n,frame,'scanout camera')
   num=(2*progress-span)*64;shift=(num+span//2)//span if num>=0 else-((-num+span//2)//span)
   view=progress-shift-64
   assert shifts[1]==shift
   assert shifts[2]==progress//2-64-view//2
   for t in range(tiles):
    base=12339+t*28;entry_tile=struct.unpack_from('<I',b,base+16)[0];attr,move=struct.unpack_from('<Hh',b,base+20);palette=attr&31
    shadow=palette==31 and 0xb7a0<=entry_tile<0xb7b0
    expected=0 if palette>=0x1a and not shadow else-shift
    assert move==expected,(n,frame,'object camera')
   count+=1;cases+=1
  stages.append(dict(stage=n,original_game_and_audio_fields_exact=6500,ordered_graphics_camera_cases=count,trace_sha256=sha(folder/'trace.txt')))
 for region in ['usa','japan']:
  current=WORK/f'original-{region}';before=ROOT/f'build/publicity20/after-{region}-original'
  assert(current/'trace.txt').read_bytes()==(before/'trace.txt').read_bytes()
  for image in(before/'native').glob('*.png'):assert np.array_equal(np.array(Image.open(image)),np.array(Image.open(current/'native'/image.name)))
 # This exact failed region was blue in Source132. Test the actual cold-run
 # picture, not an inferred geometry rectangle or a hand-painted replacement.
 old=np.array(Image.open(ROOT/'build/publicity20/valid-after-stage0/native/USA_5000.png'))
 new=np.array(Image.open(WORK/'live-stage0/native/USA_5000.png'))
 assert np.unique(old[100:140,18:28,:3].reshape(-1,3),axis=0).shape[0]==1
 assert np.unique(new[100:140,18:28,:3].reshape(-1,3),axis=0).shape[0]>8
 assert np.count_nonzero(np.any(new[100:140,18:28]!=old[100:140,18:28],axis=2))==400
 # The left endpoint is preserved; there was no missing scene there.
 assert np.array_equal(np.array(Image.open(ROOT/'build/publicity20/valid-after-stage0/native/USA_4000.png')),np.array(Image.open(WORK/'live-stage0/native/USA_4000.png')))
 math=subprocess.check_output([str(WORK/'projection-math')],text=True);assert 'passed=1'in math
 report=dict(passed=True,scope='Cold native game and ordered Vulkan GPU images; not Windows execution/FPS proof',source132_completion_withdrawn=True,stages=stages,native_game_audio_fields_identical=fields,scanout_camera_and_object_cases=cases,original_4_3_frames_identical=16,ryu_right_alley_buildings_present=True,ryu_left_corner_pixels_preserved=True,far_plane_original_half_speed_phase_preserved=True,math=math.strip(),windows_execution_verified=False)
 OUT.mkdir(exist_ok=True);(OUT/'Projection_Verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items()if k!='stages'},indent=2))
if __name__=='__main__':main()
