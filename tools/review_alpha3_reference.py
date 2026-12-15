"""Check original controller movies, actual camera endpoints and live native HUD ink."""
import argparse,concurrent.futures,json,os,re,subprocess
from pathlib import Path
from PIL import Image,ImageDraw
ROOT=Path(__file__).resolve().parents[1]
ENDS={0:(14,14),1:(14,14),2:(18,60),3:(32,32),4:(28,35),5:(0,0),6:(0,0),7:(0,0),8:(42,42),9:(7,7),10:(4,4),11:(52,40),12:(32,30),13:(5,5),14:(0,0),15:(76,72),16:(15,15),17:(6,6),21:(4,4),22:(2,14),23:(18,60),24:(6,6),25:(4,3),26:(17,17),27:(3,3),28:(46,46),29:(5,5)}
# Original match-making table, independently described in the pinned game's
# sfa3.h: Bison/Balrog/Juli/Juni use the rainy garden; the skull stage is final-only.
def stage_for(character):return 21 if character in [10,21,30,31]else character
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--run',action='store_true');p.add_argument('--jobs',type=int,default=4);p.add_argument('--standard-only',action='store_true');p.add_argument('--characters',help='Run only these comma-separated character IDs; report includes all available movies');a=p.parse_args()
    scripts=ROOT/'tests/alpha3_reference_inputs';work=ROOT/'build/alpha3_reference144/stages';work.mkdir(parents=True,exist_ok=True)
    evidence=ROOT/'evidence/alpha3_reference144';evidence.mkdir(exist_ok=True)
    ids=sorted(int(p.stem)for p in scripts.glob('*.txt')if p.stem.isdigit()and(not a.standard_only or int(p.stem)not in [21,30,31]))
    assert len(ids)>=25
    def run(character):
        stage=stage_for(character)
        hidden=character in [21,30,31];begin=3000 if hidden else 2200;fields=begin+1800
        command=[str(ROOT/'build/collection_review_native/alpha3_reference_review'),str(ROOT/'build/runtime/alpha3'),str(scripts/f'{character}.txt'),str(work/f'character{character}'),'--stage',str(stage),'--walk-begin',str(begin),'--frames',str(fields)]
        r=subprocess.run(command,cwd=ROOT,capture_output=True,text=True,env=dict(os.environ,LD_LIBRARY_PATH='/tmp/alpha-publicity-validation'))
        (work/f'character{character}.log').write_text(r.stdout+r.stderr)
        assert r.returncode==0,(character,r.stdout,r.stderr)
        print(character,r.stdout.strip(),flush=True)
    if a.run:
        (evidence/'Alpha3_Verification.json').unlink(missing_ok=True)
        runIds=list(map(int,a.characters.split(',')))if a.characters else ids
        assert set(runIds)<=set(ids)
        with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs)as pool:list(pool.map(run,runIds))
    rows=[];sheet=Image.new('RGB',(1040,len(ids)*250),(20,20,20));draw=ImageDraw.Draw(sheet)
    for row,character in enumerate(ids):
        stage=stage_for(character);folder=work/f'character{character}';log=(work/f'character{character}.log').read_text()
        match=re.search(r'fields=(\d+) walk_begin=(\d+) fight_fields=(\d+) camera=(\d+)\.\.(\d+) max_camera_step=(\d+) original=0 meter_checks=(\d+) exact_meter_pixels=(\d+) interpreted=0/0 position_assist=0',log);assert match,(character,log)
        fields,begin,fighting,lo,hi,step,checks,pixels=map(int,match.groups())
        trace=[list(map(int,line.split()))for line in(folder/'trace.txt').read_text().splitlines()]
        active=[r for r in trace if r[0]>=begin and r[1:4]==[2,4,6]];assert active
        originalLo,originalHi=active[0][6:8];left,right=ENDS[stage]
        assert (lo,hi)==(originalLo+64+left,originalHi-64-right),(character,lo,hi)
        expectedChars=(character,0 if character in [21,30,31]else character)
        assert all(r[4]==stage and r[8]==224 and tuple(r[9:11])==expectedChars for r in active),(character,active)
        corners=[list(map(int,line.split()))for line in(folder/'corners.txt').read_text().splitlines()];assert len(corners)==2
        for side,label in enumerate(['left','right']):
            _,field,camera,number=next(r for r in corners if r[0]==side);assert number==stage and camera==[lo,hi][side]
            image=Image.open(folder/(label+'.ppm'));assert image.size==(512,224);sheet.paste(image,(side*528,row*250+22));draw.text((side*528+2,row*250+4),f'Character{character}/stage{stage}, {label}, field{field}, camera{camera}',fill='white')
        rows.append(dict(character=character,stage=stage,fields=fields,walk_begin=begin,normal_controller=True,private_position_assist=False,guest_stage_RAM_writes=False,original_random_cell=character in [21,30,31],corners=corners,camera=[lo,hi],max_camera_step=step,meter_checks=checks,exact_meter_pixels=pixels,interpreted=0))
    sheet.save(evidence/'Alpha3_All_Checked_Corners.png')
    report=dict(stages=len({r['stage']for r in rows}),characters=len(rows),fields=sum(r['fields']for r in rows),live_meter_checks=sum(r['meter_checks']for r in rows),exact_meter_pixels=sum(r['exact_meter_pixels']for r in rows),cases=rows,visual_acceptance='Requires separate personal image review',windows_runtime_FPS_claim=False)
    (evidence/'Alpha3_Verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:report[k]for k in ['stages','characters','fields','live_meter_checks','exact_meter_pixels']}))
if __name__=='__main__':main()
