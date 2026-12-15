"""Check original HYPER UI movies, exact-field corners and native meter ink.

Graphics-only diagnostic: the original guest sound-mailbox acknowledgement is
retained, but host music mixing is excluded. This is not an audio/FPS test.
"""
import hashlib,json,re
from pathlib import Path
from PIL import Image,ImageDraw
from review_alpha3_reference import ENDS
ROOT=Path(__file__).resolve().parents[1]
def main():
 source=(ROOT/'cache/anthology/recovered_ro9/program.bin').read_bytes();assert hashlib.sha256(source).hexdigest()=='e1a91fadc8214068c938e92673e1c74966fe0fc51bf6d1324535baeeb6bf22d9'
 # The original version-to-default-stage lookup returns Great Wall0,
 # waterfall1 or cave2; do not identify a HYPER stage from the fighter ID.
 assert source[0x1266c:0x12672]==bytes.fromhex('41f90009c0e0')
 table=[source[(0x9c0e0+i)^1]for i in range(128)]
 assert table==[2]*48+[0]*16+[1]*64
 work=ROOT/'build/hyper_reference146';out=ROOT/'evidence/hyper_reference146';out.mkdir(exist_ok=True);rows=[]
 ids=sorted(int(p.stem)for p in(ROOT/'tests/hyper_reference_inputs').glob('*.txt')if p.stem.isdigit());assert len(ids)==33
 cases=[(f'character{c}',work/'stages'/f'character{c}',work/'stages'/f'character{c}.log',c,None,None)for c in ids]
 cases += [(name,work/'styles'/name,work/'styles'/f'{name}.log',0,stage,version)for name,stage,version in [('alpha',0,48),('alpha2',1,64),('gold',1,96),('alpha3',2,0)]]
 for name,folder,logfile,character,expectedStage,version in cases:
  log=logfile.read_text();m=re.search(r'fields=(\d+) walk_begin=(\d+) fight_fields=(\d+) camera=(\d+)\.\.(\d+) max_camera_step=(\d+) original=0 meter_checks=(\d+) exact_meter_pixels=(\d+) interpreted=0/0 position_assist=0 native_audio_mixing_excluded=1',log);assert m,(name,log)
  fields,begin,fighting,lo,hi,step,checks,pixels=map(int,m.groups());trace=[list(map(int,line.split()))for line in(folder/'trace.txt').read_text().splitlines()];active=[r for r in trace if r[0]>=begin and r[1:4]==[2,4,6]];assert active
  stage=active[0][4];originalLo,originalHi=active[0][6:8];left,right=ENDS[stage]
  assert stage in[0,1,2]and(expectedStage is None or stage==expectedStage)
  assert(lo,hi)==(originalLo+64+left,originalHi-64-right),(name,lo,hi)
  assert all(r[4]==stage and r[8]==224 and r[11:13]==[character]*2 for r in active),(name,active)
  if version is not None:assert all(r[9:11]==[version]*2 for r in active)
  corners=[list(map(int,line.split()))for line in(folder/'corners.txt').read_text().splitlines()];assert len(corners)==2
  for side,label in enumerate(['left','right']):
   _,field,camera,number=next(r for r in corners if r[0]==side);assert number==stage and camera==[lo,hi][side];assert Image.open(folder/(label+'.ppm')).size==(512,224)
  rows.append(dict(name=name,character=character,native_stage=stage,native_version=active[0][9],fields=fields,corners=corners,camera=[lo,hi],max_camera_step=step,meter_checks=checks,exact_meter_pixels=pixels,normal_controller=True,stage_RAM_writes=False,position_assist=False,host_audio_mixing_excluded=True))
 def sheet(items,filename):
  im=Image.new('RGB',(1040,len(items)*250),'#151515');draw=ImageDraw.Draw(im)
  for row,r in enumerate(items):
   folder=work/('stages'if r['name'].startswith('character')else'styles')/r['name']
   for side,label in enumerate(['left','right']):
    _,field,camera,stage=next(c for c in r['corners']if c[0]==side);draw.text((side*528+2,row*250+4),f"HYPER {r['name']}, {label}, stage{stage}, field{field}, camera{camera}",fill='white');im.paste(Image.open(folder/(label+'.ppm')),(side*528,row*250+22))
  im.save(out/filename)
 sheet(rows[:33],'Hyper_All_Checked_Corners.png');sheet(rows[33:],'Hyper_Original_Style_Corners.png')
 for n in range(0,33,6):sheet(rows[n:min(n+6,33)],f'Hyper_Inspection_{n//6+1}.png')
 report=dict(source_checkpoint=146,scope='33 fixed-roster native UI routes (including native Classic labels), plus four original version selections and their three default arenas; not every hidden mode combination',source_program_sha256=hashlib.sha256(source).hexdigest(),original_stage_lookup='126668 / table9C0E0',cases=rows,fields=sum(r['fields']for r in rows),live_meter_checks=sum(r['meter_checks']for r in rows),exact_meter_pixels=sum(r['exact_meter_pixels']for r in rows),visual_acceptance='Separate personal inspection required',windows_runtime_FPS_claim=False,audio_acceptance_claim=False,production_audio_or_art_changes=False)
 (out/'Hyper_Verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:report[k]for k in ['fields','live_meter_checks','exact_meter_pixels']}))
if __name__=='__main__':main()
