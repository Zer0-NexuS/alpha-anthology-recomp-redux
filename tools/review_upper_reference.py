"""Audit original Upper controller matches and exact-field corner/HUD captures."""
import argparse,concurrent.futures,hashlib,json,os,re,subprocess
from pathlib import Path
from PIL import Image,ImageDraw
from review_alpha3_reference import ENDS
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--run',action='store_true');p.add_argument('--jobs',type=int,default=4);p.add_argument('--characters');a=p.parse_args()
 source=(ROOT/'cache/anthology/recovered_ro5/program.bin').read_bytes();assert hashlib.sha256(source).hexdigest()=='87a1a6cc6350ffe19d177678fd7fa533b2f62287f507e4e2f34b93ee218680ee'
 # Original match-making fn0554D6, called at054D9A, reads B2150.
 # The separate A10D0 helper is not the match-maker for this original UI route.
 assert source[0x554da:0x554e0]==bytes.fromhex('41f9000b2150')
 table=[source[(0xb2150+i)^1]for i in range(38)]
 scripts=ROOT/'tests/upper_reference_inputs';ids=sorted(int(p.stem)for p in scripts.glob('*.txt')if p.stem.isdigit());assert len(ids)in[33,34,35]
 work=ROOT/'build/upper_reference145/stages';work.mkdir(parents=True,exist_ok=True);evidence=ROOT/'evidence/upper_reference145';evidence.mkdir(exist_ok=True)
 def run(character):
  stage=table[character];command=[str(ROOT/'build/collection_review_native/upper_reference_review'),str(ROOT/'build/runtime/upper'),str(scripts/f'{character}.txt'),str(work/f'character{character}'),'--stage',str(stage),'--walk-begin','3000','--frames','4800']
  r=subprocess.run(command,cwd=ROOT,capture_output=True,text=True,env=dict(os.environ,LD_LIBRARY_PATH='/tmp/alpha-publicity-validation'));(work/f'character{character}.log').write_text(r.stdout+r.stderr);assert r.returncode==0,(character,r.stdout,r.stderr);print(character,r.stdout.strip(),flush=True)
 if a.run:
  runIds=list(map(int,a.characters.split(',')))if a.characters else ids;assert set(runIds)<=set(ids)
  with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs)as pool:list(pool.map(run,runIds))
 rows=[];sheet=Image.new('RGB',(1040,len(ids)*250),'#141414');draw=ImageDraw.Draw(sheet)
 for row,character in enumerate(ids):
  stage=table[character];folder=work/f'character{character}';log=(work/f'character{character}.log').read_text()
  match=re.search(r'fields=(\d+) walk_begin=(\d+) fight_fields=(\d+) camera=(\d+)\.\.(\d+) max_camera_step=(\d+) original=0 meter_checks=(\d+) exact_meter_pixels=(\d+) interpreted=0/0 position_assist=0',log);assert match,(character,log)
  fields,begin,fighting,lo,hi,step,checks,pixels=map(int,match.groups());trace=[list(map(int,line.split()))for line in(folder/'trace.txt').read_text().splitlines()];active=[r for r in trace if r[0]>=begin and r[1:4]==[2,4,6]];assert active
  originalLo,originalHi=active[0][6:8];left,right=ENDS.get(stage,(0,0));assert(lo,hi)==(originalLo+64+left,originalHi-64-right),(character,lo,hi)
  assert all(r[4]==stage and r[8]==224 and tuple(r[9:11])==(character,{36:2,37:21}.get(character,character))for r in active),(character,active)
  corners=[list(map(int,line.split()))for line in(folder/'corners.txt').read_text().splitlines()];assert len(corners)==2,(character,corners)
  for side,label in enumerate(['left','right']):
   _,field,camera,number=next(r for r in corners if r[0]==side);assert number==stage and camera==[lo,hi][side];image=Image.open(folder/(label+'.ppm'));assert image.size==(512,224);sheet.paste(image,(side*528,row*250+22));draw.text((side*528+2,row*250+4),f'Upper character{character}/stage{stage}, {label}, field{field}, camera{camera}',fill='white')
  rows.append(dict(character=character,stage=stage,fields=fields,normal_controller=True,original_Start_roulette=character in[36,37],stage_RAM_writes=False,position_assist=False,corners=corners,camera=[lo,hi],max_camera_step=step,meter_checks=checks,exact_meter_pixels=pixels,interpreted=0))
 sheet.save(evidence/'Upper_All_Checked_Corners.png');report=dict(stages=len({r['stage']for r in rows}),characters=len(rows),fields=sum(r['fields']for r in rows),live_meter_checks=sum(r['meter_checks']for r in rows),exact_meter_pixels=sum(r['exact_meter_pixels']for r in rows),stage_table_address='B2150',original_match_making_table=table,cases=rows,visual_acceptance='Requires separate personal image review',windows_runtime_FPS_claim=False)
 (evidence/'Upper_Verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:report[k]for k in ['stages','characters','fields','live_meter_checks','exact_meter_pixels']}))
if __name__=='__main__':main()
