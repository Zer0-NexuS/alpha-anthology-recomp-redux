"""Reject missing meter ink using isolated original HUD pixels at real corners."""
import hashlib,json
from pathlib import Path
import numpy as np
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
def main():
 cases=[];total=[0,0]
 for stage in range(13):
  for field in (2600,3400):
   base=ROOT/'build/alpha_gold/final'/f'stage{stage}'
   old=np.array(Image.open(ROOT/f'evidence/alpha_gold/rejected137/native/stage{stage}-{field}.ppm'))
   new=np.array(Image.open(base/f'{field}.ppm'))
   ink=np.fromfile(base/f'{field}-hud-ink.pixels',dtype='<u4').reshape(224,384)
   allowed=np.zeros((224,512),bool);lost=[0,0];checked=[0,0]
   for y,x in np.argwhere((ink&0x40000000)!=0):
    assert y>=200
    side=int(x>=192);dest=x+side*128
    rgb=np.array([ink[y,x]&255,(ink[y,x]>>8)&255,(ink[y,x]>>16)&255],np.uint8)
    assert np.array_equal(new[y,dest],rgb),('Missing native meter ink',stage,field,x,y)
    allowed[y,dest]=True;checked[side]+=1
    if not np.array_equal(old[y,dest],rgb):lost[side]+=1;total[side]+=1
   changed=np.any(old!=new,axis=2)
   assert not np.any(changed&~allowed),('Non-HUD picture changed',stage,field)
   cases.append(dict(stage=stage,field=field,checked_original_ink_pixels=checked,previously_missing_pixels=lost,remaining_missing_pixels=[0,0],all_stage_fighter_pixels_unchanged=True,hud_oracle_sha256=hashlib.sha256((base/f'{field}-hud-ink.pixels').read_bytes()).hexdigest()))
 assert min(total)>0,('Regression must reproduce both meter sides',total)
 out=dict(passed=True,negative_control_checkpoint137_fails_both_sides=True,old_missing_pixels=total,remaining_missing_pixels=[0,0],original_hud_only_oracle=True,cases=cases,windows_runtime_fps_claim=False)
 (ROOT/'evidence/alpha_gold/Shadow_Regression.json').write_text(json.dumps(out,indent=2)+'\n')
 print(json.dumps(dict(passed=True,corner_frames=len(cases),restored_original_pixels=total,remaining_missing_pixels=[0,0])))
if __name__=='__main__':main()
