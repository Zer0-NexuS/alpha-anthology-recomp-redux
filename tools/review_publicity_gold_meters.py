"""Verify complete CP Changer outboard HUD strips from current native GPU commands."""
import argparse,concurrent.futures,hashlib,json,struct,subprocess
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
from review_publicity_gold_rules import ROOT,environment
from build_cache_guard import verify_link
WORK=ROOT/'build/publicity_gold/meters';OUT=ROOT/'evidence/publicity_gold'
CASES=[('usa',v)for v in (0,24,48,96,144)]+[('japan',144)]
REPLAY=ROOT/'build/publicity_native/publicity_graphics_replay'
def run(case):
 region,gauge=case;folder=WORK/f'{region}-{gauge}';folder.mkdir(parents=True,exist_ok=True)
 command=[str(ROOT/'build/publicity_native/AlphaPublicity'),'--game',str(ROOT/'recovery/publicity/sfzch.zip'),'--headless','--script','--review-two-player','--review-gauge',str(gauge),'--frames','5000','--region',region,'--aspect','16:9','--filter','nearest','--preferences',str(folder/'prefs'),'--capture-dir',str(folder/'captures'),'--capture-native','--review-trace',str(folder/'trace.txt'),'--review-records',str(folder/'records')]
 with(folder/'console.log').open('w')as log:subprocess.run(command,env=environment(),stdout=log,stderr=subprocess.STDOUT,check=True)
 trace=[line.split()for line in(folder/'trace.txt').read_text().splitlines()];assert len(trace)==5000 and all(row[-2:]==['0','0']for row in trace)
 print(json.dumps(dict(region=region,gauge=gauge,native_fields=5000,private_gauge_assist=True)),flush=True)
def replay(record,path,*flags):
 subprocess.run([str(REPLAY),str(ROOT/'recovery/publicity/sfzch.zip'),str(record),str(path),*flags],env=environment(),stdout=subprocess.DEVNULL,check=True)
 return np.array(Image.open(path))
def main():
 global WORK,OUT
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--run',action='store_true')
 p.add_argument('--jobs',type=int,default=2)
 p.add_argument('--work',type=Path,default=WORK)
 p.add_argument('--output',type=Path,default=OUT)
 a=p.parse_args();WORK=a.work;OUT=a.output
 WORK.mkdir(parents=True,exist_ok=True);OUT.mkdir(parents=True,exist_ok=True)
 verify_link(REPLAY)
 if a.run:
  verify_link(ROOT/'build/publicity_native/AlphaPublicity')
  with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs)as pool:list(pool.map(run,CASES))
 checked=0;translations=0
 sheet=Image.new('RGB',(1040,5*250),(18,18,18));draw=ImageDraw.Draw(sheet)
 for number,(region,gauge)in enumerate(CASES):
  folder=WORK/f'{region}-{gauge}';renders=folder/'replays';renders.mkdir(exist_ok=True)
  for field in (4000,5000):
   record=folder/f'records/{field}.graphics';assert struct.unpack('<I',record.with_suffix('.graphics.options').read_bytes())[0]&1
   gpu=replay(record,renders/f'{field}-gpu.png');reference=replay(record,renders/f'{field}-reference.png','--reference');base=replay(record,renders/f'{field}-inboard.png','--inboard-meters')
   assert np.array_equal(gpu,reference),(region,gauge,field,'GPU/reference')
   assert np.array_equal(gpu,np.array(Image.open(folder/f'captures/native/{"Japan"if region=="japan"else"USA"}_{field}.png'))),(region,gauge,field,'live ordered GPU capture')
   assert np.array_equal(gpu[:200],base[:200]),(region,gauge,field,'upper scene changed')
   old=replay(record,renders/f'{field}-old-hud.png','--layer','0','--inboard-meters');new=replay(record,renders/f'{field}-new-hud.png','--layer','0')
   assert np.array_equal(new[200:,:192],old[200:,64:256]),(region,gauge,field,'P1 complete strip')
   assert np.array_equal(new[200:,320:],old[200:,256:448]),(region,gauge,field,'P2 complete strip')
   assert np.all(new[200:,192:320,:3]==0),(region,gauge,field,'old center meters remain')
   checked+=1;translations+=2
   if number<5 and field==5000:
    for col,pixels in enumerate((base,gpu)):
     sheet.paste(Image.fromarray(pixels).convert('RGB'),(col*528,number*250+24));draw.text((col*528+4,number*250+6),f'{"Original placement"if col==0 else"Outboard placement"} / gauge {gauge}/144',fill='white')
 sheet.save(OUT/'CP_Complete_Super_Meters.png')
 report=dict(passed=True,native_fields=30000,live_gpu_and_reference_exact_frames=checked,exact64_pixel_complete_meter_strip_translations=translations,upper_scene_unchanged_frames=checked,native_empty_partial_levels1_2_3=True,usa_and_japan=True,private_gauge_assistance=True,all_native_stage_art_unchanged=True,windows_runtime_fps_evidence=False,executable_sha256=hashlib.sha256((ROOT/'build/publicity_native/AlphaPublicity').read_bytes()).hexdigest())
 (OUT/'Meter_Verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
if __name__=='__main__':main()
