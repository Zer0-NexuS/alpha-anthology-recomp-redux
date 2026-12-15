"""Cold original-input stage checks for the Gold-style Alpha2 arena."""
import argparse,concurrent.futures,hashlib,json,re,subprocess
from pathlib import Path
from PIL import Image,ImageDraw
ROOT=Path(__file__).resolve().parents[1]
ENDS=[(64,60),(10,10),(6,6),(76,0),(8,10),(0,0),(35,36),(14,12),(7,2),(8,8),(72,0),(54,36),(17,16),(45,5),(29,29),(19,19),(0,0),(0,0)]
def main():
 p=argparse.ArgumentParser();p.add_argument('--run',action='store_true');p.add_argument('--jobs',type=int,default=2);a=p.parse_args()
 work=ROOT/'build/gold_rules_alpha2';evidence=ROOT/'evidence/gold_rules';evidence.mkdir(exist_ok=True)
 def run(stage):
  folder=work/f'verified-stage{stage}';command=[str(ROOT/'build/gold_rules_native/gold_rules_family'),str(ROOT/'build/runtime/alpha2'),str(ROOT/f'tests/gold_rules_inputs/alpha2-{stage}.txt'),str(folder),'--stage',str(stage),'--motion-assist']
  result=subprocess.run(command,cwd=ROOT,capture_output=True,text=True);(work/f'verified-stage{stage}.log').write_text(result.stdout+result.stderr);assert result.returncode==0,(stage,result.stdout,result.stderr)
  print(result.stdout.strip(),flush=True)
 if a.run:
  with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs)as pool:list(pool.map(run,range(18)))
 rows=[];sheet=Image.new('RGB',(1040,18*250),(20,20,20));draw=ImageDraw.Draw(sheet)
 for stage in range(18):
  folder=work/f'verified-stage{stage}';log=(work/f'verified-stage{stage}.log').read_text();m=re.search(r'camera=(\d+)\.\.(\d+) max_camera_step=(\d+)',log);assert m,stage
  lo,hi,step=map(int,m.groups());assert (lo,hi)==(320+ENDS[stage][0],576-ENDS[stage][1]),(stage,lo,hi)
  trace=[list(map(int,line.split()))for line in(folder/'trace.txt').read_text().splitlines()]
  assert all(row[5]==stage and row[9]==224 for row in trace if row[1:4]==[2,4,4]),stage
  for side,field in enumerate([2100,3100]):
   image=Image.open(folder/f'{field}.ppm');assert image.size==(512,224);sheet.paste(image,(side*528,stage*250+22));draw.text((side*528+4,stage*250+5),f'Stage{stage} / '+('left'if side==0 else'right')+f' / camera {lo if side==0 else hi}',fill='white')
  rows.append(dict(stage=stage,fields=3200,original_controller_selection=True,guest_stage_RAM_writes=False,private_player_position_assist=True,main_and_sound_interpreted=0,camera=[lo,hi],maximum_camera_step_including_native_shake=step,full_height_lines=224,script_sha256=hashlib.sha256((ROOT/f'tests/gold_rules_inputs/alpha2-{stage}.txt').read_bytes()).hexdigest()))
 sheet.save(evidence/'Alpha2_All_Stages_Both_Corners.png')
 report=dict(camera_checks_passed=True,visual_acceptance='Separate manual image review required; camera bounds alone do not validate native scenery',scope='Original controller selection and native collision/camera/scanout runs with private position assistance; not Windows runtime/FPS or full controller acceptance',stages=rows,original_fields=sum(r['fields']for r in rows),camera_rules='Gold native camera and viewport instructions with per-stage ends',original_pixel_stride=1,windows_execution=False)
 (evidence/'Alpha2_Verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(dict(camera_checks_passed=True,stages=18,fields=18*3200)))
if __name__=='__main__':main()
