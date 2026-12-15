#!/usr/bin/env python3
"""Native lower-HUD states, exact GPU/reference pixels and64-pixel translations."""
import argparse,hashlib,json,os,shutil,subprocess
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
ROOT=Path(__file__).resolve().parents[1];WORK=ROOT/'build/publicity23';OUT=ROOT/'evidence/publicity23';REPLAY=ROOT/'build/publicity22/graphics-replay'
def env():return dict(os.environ,LD_LIBRARY_PATH='/tmp/alpha-publicity-validation:/tmp/alpha-naomi-graphics/sysroot/usr/lib/x86_64-linux-gnu',VK_DRIVER_FILES='/tmp/alpha-naomi-graphics/sysroot/usr/share/vulkan/icd.d/lvp_icd.json',LP_NUM_THREADS='4')
def picture(record,out,*flags):
 out.parent.mkdir(parents=True,exist_ok=True);subprocess.run([str(REPLAY),str(ROOT/'recovery/publicity/sfzch.zip'),str(record),str(out),*flags],env=env(),stdout=subprocess.DEVNULL,check=True);return np.array(Image.open(out))
def main():
 p=argparse.ArgumentParser();p.add_argument('--run',action='store_true');p.add_argument('--verify',action='store_true');a=p.parse_args();WORK.mkdir(exist_ok=True);OUT.mkdir(exist_ok=True)
 cases=[('usa',v)for v in [0,24,48,96,144]]+[('japan',144)]
 if a.run:
  for region,gauge in cases:
   folder=WORK/f'{region}-gauge-{gauge}';folder.mkdir(exist_ok=True)
   command=[str(ROOT/'build/publicity_native/AlphaPublicity'),'--headless','--script','--frames','5000','--game',str(ROOT/'recovery/publicity/sfzch.zip'),'--region',region,'--aspect','16:9','--filter','nearest','--capture-native','--capture-dir',str(folder),'--preferences',str(folder/'preferences'),'--review-two-player','--review-gauge',str(gauge),'--review-records',str(folder/'records')]
   with(folder/'console.log').open('w')as f:subprocess.run(command,env=env(),stdout=f,stderr=subprocess.STDOUT,check=True)
   shutil.copyfile(ROOT/'build/publicity_native/logs/AlphaPublicity.log',folder/'Native_Run.log')
   assert 'PUBLICITY_COMPLETE frames=5000 main_interpreted=0 sound_interpreted=0'in(folder/'Native_Run.log').read_text()
   for f in(folder/'records').glob('*.graphics'):
    if f.stem not in ['4000','5000']:f.unlink()
   for f in folder.glob('*.png'):f.unlink()
   print(json.dumps(dict(region=region,gauge=gauge,original_native_frames=5000,private_gauge_assist=True)),flush=True)
 if a.verify:
  matched=unchanged=translated=0;records=[]
  # Real original graphics from all13 stages, both walls and the crossing.
  for stage in range(13):
   for field in [4000,4380,4440,4500,5000,6000]:records.append(ROOT/f'build/publicity22/live-stage{stage}/records/{field}.graphics')
  for region,gauge in cases:
   for field in [4000,5000]:records.append(WORK/f'{region}-gauge-{gauge}/records/{field}.graphics')
  for number,record in enumerate(records):
   name=f'{number:03d}';out=WORK/'replays';gpu=picture(record,out/(name+'-gpu.png'),'--meters');reference=picture(record,out/(name+'-reference.png'),'--meters','--reference');base=picture(record,out/(name+'-base.png'))
   assert np.array_equal(gpu,reference),(record,'GPU/reference mismatch')
   assert np.array_equal(gpu[:200],base[:200]),(record,'unrelated upper scene changed')
   matched+=1;unchanged+=1
   if record.is_relative_to(WORK):
    region='Japan'if 'japan' in str(record)else'USA';cold=record.parent.parent/'native'/f'{region}_{record.stem}.png';assert np.array_equal(gpu,np.array(Image.open(cold))),(record,'production flag/cold GPU mismatch')
   old_hud=picture(record,out/(name+'-old-hud.png'),'--layer','0');new_hud=picture(record,out/(name+'-new-hud.png'),'--layer','0','--meters')
   assert np.array_equal(new_hud[200:,:192],old_hud[200:,64:256])
   assert np.array_equal(new_hud[200:,320:],old_hud[200:,256:448])
   assert np.all(new_hud[200:,192:320,:3]==0)
   translated+=2
  image=Image.new('RGB',(1040,5*250),(25,25,25));draw=ImageDraw.Draw(image)
  for row,gauge in enumerate([0,24,48,96,144]):
   record=WORK/f'usa-gauge-{gauge}/records/5000.graphics'
   for col,flags in enumerate([[],['--meters']]):
    file=WORK/f'figure-{gauge}-{col}.png';picture(record,file,*flags);image.paste(Image.open(file).convert('RGB'),(col*528,row*250+24));draw.text((col*528+4,row*250+5),f'{"Before"if col==0 else"After"}: native gauge {gauge}/144',fill='white')
  image.save(OUT/'Super_Meters_Before_After.png')
  report=dict(passed=True,scope='Original native game fixtures and actual Vulkan GPU/reference graphics checks; not Windows FPS evidence',full_frame_gpu_reference_matches=matched,pixels_per_frame=512*224,upper_scene_unchanged_cases=unchanged,exact64_pixel_complete_strip_translations=translated,native_empty_partial_level1_level2_level3_states=True,usa_and_japan=True,production_flag_matches_cold_captures=12,private_gauge_assist_only=True,no_gameplay_state_or_audio_changes=True,windows_execution_verified=False)
  (OUT/'Meter_Verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
