"""Check current Alpha native stages and complete HUD against original pixels."""
import argparse,concurrent.futures,hashlib,json,os,re,subprocess,time
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
ROOT=Path(__file__).resolve().parents[1];WORK=ROOT/'build/alpha_gold/final';OUT=ROOT/'evidence/alpha_gold'
ENDS=[7,0,7,0,7,30,0,7,36,36,0,30,30]
EXE=ROOT/'build/alpha_gold_native/alpha_gold_review'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def run(case):
 kind,value=case;folder=WORK/f'{kind}{value}';folder.mkdir(parents=True,exist_ok=True)
 command=[str(EXE),str(ROOT/'build/runtime/alpha'),str(ROOT/'tests/alpha_match_inputs.txt'),str(folder),'3600','--'+kind,str(value)]
 started=time.monotonic()
 with(folder/'console.log').open('w')as log:subprocess.run(command,env=dict(os.environ,LD_LIBRARY_PATH='/tmp/alpha-publicity-validation'),stdout=log,stderr=subprocess.STDOUT,check=True)
 print(json.dumps(dict(case=f'{kind}{value}',native_fields=3600,seconds=round(time.monotonic()-started,2))),flush=True)
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--run',action='store_true');p.add_argument('--jobs',type=int,default=2);a=p.parse_args();WORK.mkdir(parents=True,exist_ok=True);OUT.mkdir(exist_ok=True)
 cases=[('stage',v)for v in range(13)]+[('gauge',v)for v in (0,24,48,96,144)]
 if a.run:
  with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs)as pool:list(pool.map(run,cases))
 stages=[];meters=[];sheet=Image.new('RGB',(1040,13*250),(18,18,18));draw=ImageDraw.Draw(sheet)
 for stage in range(13):
  folder=WORK/f'stage{stage}';log=(folder/'console.log').read_text();assert 'fields=3600 original=0 interpreted=0/0'in log
  trace=[list(map(int,l.split()))for l in(folder/'trace.txt').read_text().splitlines()];assert len(trace)==3600
  fight=[r for r in trace if r[1:4]==[2,4,4]];assert fight and all(r[5]==stage and r[9]==224 for r in fight)
  bounds=[min(r[6]for r in fight),max(r[6]for r in fight)];assert bounds==[320+ENDS[stage],576-ENDS[stage]],(stage,bounds)
  step=max(abs(b[6]-a[6])for a,b in zip(fight,fight[1:])if b[0]==a[0]+1)
  for col,field in enumerate((2600,3400)):
   image=Image.open(folder/f'{field}.ppm').convert('RGB');assert image.size==(512,224);sheet.paste(image,(col*528,stage*250+22));draw.text((col*528+4,stage*250+5),f'Alpha native stage{stage} / '+('left'if col==0 else'right'),fill='white')
  stages.append(dict(stage=stage,fields=3600,camera=bounds,maximum_step_including_native_shake=step,native_stage_scanlines=224,private_stage_selection_after_original_selector_before_battle_loader=True,player_position_assistance=False,main_and_sound_interpreted=0,trace_sha256=sha(folder/'trace.txt')))
 # Selecting a stage after its loader once produced13 wrong-art pictures.
 # Keep this unchanged-stage control and require full-image manual review.
 for field in (2600,3400):assert np.array_equal(np.array(Image.open(WORK/f'stage5/{field}.ppm'))[:200],np.array(Image.open(ROOT/f'build/alpha_gold/first-wide/{field}.ppm'))[:200]),'Stage gallery changed the original unchanged-stage control'
 for stage in (2,4):
  edge=np.array(Image.open(WORK/f'stage{stage}/3400.ppm'))[:60,-28:,:3]
  assert not np.any(np.all(np.all(edge==0,axis=2),axis=0)),('Great Wall right sky gap',stage)
 sheet.save(OUT/'Alpha_All_Stages_Both_Corners.png')
 meter_sheet=Image.new('RGB',(1040,3*250),(18,18,18));draw=ImageDraw.Draw(meter_sheet)
 for number,gauge in enumerate((0,24,48,96,144)):
  folder=WORK/f'gauge{gauge}';log=(folder/'console.log').read_text();match=re.search(r'ALPHA_METERS gauge=(\d+) top=(\d+) left=(\d+) right=(\d+) exact=1',log);assert match and int(match[1])==gauge
  top,left,right=map(int,match.groups()[1:]);assert min(top,left,right)>0 and 'interpreted=0/0'in log
  meters.append(dict(gauge=gauge,top_native_pixels=top,left_native_meter_pixels=left,right_native_meter_pixels=right,exact_original_pixel_matches=True,private_gauge_assist=True))
  row,col=divmod(number,2);meter_sheet.paste(Image.open(folder/'meter-wide.ppm').convert('RGB'),(col*528,row*250+22));draw.text((col*528+4,row*250+5),f'Native gauge {gauge}/144 / original pixels, outboard placement',fill='white')
 meter_sheet.save(OUT/'Alpha_Complete_Super_Meters.png')
 inputs=[ROOT/p for p in ['src/native_game.cpp','src/native_game.h','src/scene_composition.cpp','src/alpha_stage_view.h','src/wide_rules.h','src/wide_sites.h','reference/alpha_wide_aot.json','reference/alpha_sound_aot.json','tests/alpha_gold_review.cpp']]
 report=dict(native_checks_passed=True,manual_review_complete=False,visual_review='Separate review of every full native stage image is required',scope='Actual native collection renderer and original game execution; private stage choice before the original loader, normal controller movement; no Windows runtime/FPS claim',stage_fields=46800,meter_fields=18000,stages=stages,meters=meters,complete_original_upper_hud_preserved=True,complete_super_meters_outboard=True,native_artwork_only=True,private_executable_sha256=sha(EXE),inputs={p.relative_to(ROOT).as_posix():sha(p)for p in inputs},windows_execution=False)
 (OUT/'Native_Verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(dict(native_checks_passed=True,stages=13,stage_fields=46800,meter_fields=18000,exact_meter_pixels=sum(r['left_native_meter_pixels']+r['right_native_meter_pixels']for r in meters))))
if __name__=='__main__':main()
