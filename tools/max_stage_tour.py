#!/usr/bin/env python3
"""Run original-controller Free Battle routes across all 38 MAX stage choices."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor,as_completed
import argparse,hashlib,json,os,re,shutil,subprocess
from PIL import Image,ImageDraw

ROOT=Path(__file__).resolve().parents[1]
WORK=ROOT/'build/max_stage_tour'
OUT=ROOT/'evidence/max_native_layout/stages'

def main():
    global WORK,OUT
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--left-wall',action='store_true');parser.add_argument('--crossing',action='store_true');parser.add_argument('--jobs',type=int,default=3);parser.add_argument('--choices',help='Optional comma-separated original choices for focused regressions');parser.add_argument('--work',type=Path,help='Separate private run folder');parser.add_argument('--output',type=Path,help='Separate evidence folder');args=parser.parse_args()
    if args.left_wall and args.crossing:raise ValueError('Choose a wall or a full crossing')
    if args.left_wall:WORK=ROOT/'build/max_stage_left_tour';OUT=ROOT/'evidence/max_native_layout/stages_left_wall'
    if args.crossing:WORK=ROOT/'build/max_stage_crossing_tour';OUT=ROOT/'evidence/max_stage_crossing_tour'
    selected=set(map(int,args.choices.split(','))) if args.choices else set(range(1,39))
    if not selected or not selected<=set(range(1,39)):raise ValueError('Invalid stage choice')
    if args.choices:WORK=ROOT/'build/max_stage_crossing_targeted';OUT=ROOT/'evidence/max_stage_crossing_targeted'
    if args.work:WORK=args.work.resolve()
    if args.output:OUT=args.output.resolve()
    field=7500 if args.crossing else 5200 if args.left_wall else 4800
    OUT.mkdir(parents=True,exist_ok=True);WORK.mkdir(parents=True,exist_ok=True)
    binary=ROOT/'build/max_native/max_boot'
    shutil.copyfile(binary,WORK/'max_boot_frozen');shutil.copymode(binary,WORK/'max_boot_frozen');binary=WORK/'max_boot_frozen'
    image=(ROOT/'cache/psp/max_image.bin').read_bytes()
    stages=image[0x08A2B3E6-0x08804000:0x08A2B3E6-0x08804000+38]
    if len(stages)!=38 or len(set(stages))!=38 or max(stages)>41:raise ValueError('Original stage-choice mapping changed')
    base=[s for s in (ROOT/'tests/max_free_battle_confirm_inputs.txt').read_text().splitlines()if int(s.split()[0])<=3704]
    plan=[]
    for choice,stage in enumerate(stages,1):
        if choice not in selected:continue
        folder=WORK/f'{choice:02}';folder.mkdir(exist_ok=True)
        inputs=base[:]
        for n in range(choice):inputs += [f'{3800+4*n} 0040',f'{3802+4*n} 0000']
        inputs += ['4000 4000','4004 0000']
        if args.left_wall:inputs += ['4600 0080']
        if args.crossing:inputs += ['4600 0080','5300 0020','6500 0080','7300 0000']
        script=folder/'inputs.txt';script.write_text('\n'.join(inputs)+'\n')
        user=folder/'user'
        user.mkdir(exist_ok=True)
        plan.append(dict(choice=choice,expected_stage=stage,input_sha256=hashlib.sha256(script.read_bytes()).hexdigest()))
    (OUT/'plan.json').write_text(json.dumps(dict(routes=plan,source_table='0x08A2B3E6',original_inputs=True,capture_field=field,left_wall=args.left_wall,probe_sha256=hashlib.sha256(binary.read_bytes()).hexdigest(),windows_gpu_execution=False),indent=2)+'\n')
    def run(route):
        choice=route['choice'];folder=WORK/f'{choice:02}';log=OUT/f'{choice:02}.log';capture=folder/'frame.ppm'
        env={**os.environ,'MAX_SAVE_ROOT':str(folder/'user'),'MAX_NATIVE_LAYOUT_MODE':'1',
             'MAX_NATIVE_WIDE_REFERENCE':'1','MAX_CAPTURE_FRAME':str(field),'MAX_CAPTURE_FROM':str(4500 if args.crossing else field),
             'MAX_CAPTURE_EVERY':'100','MAX_TRACE_SELECTION':'1'}
        for key in ['MAX_TRACE_PIXEL','MAX_STAGE_TILE_TRACE','MAX_GPU_CAPTURE','MAX_LAYOUT_SCRIPT']:env.pop(key,None)
        with log.open('w') as output:
            result=subprocess.run([str(binary),str(ROOT/'cache/psp/max_image.bin'),
                str(ROOT/'build/audio_reference/files'),'180000000',str(capture),str(folder/'inputs.txt')],cwd=ROOT,env=env,stdout=output,stderr=subprocess.STDOUT)
        text=log.read_text();state=re.findall(r'MAX_STAGE_ROUTE frame='+str(field)+r' mode=(\d+) choice=(\d+) stage=(\d+) screen=(\d+) phase=(\d+)',text)
        clean=bool(re.search(r'MAX_BOOT status=77 .*missing=0 bad_memory=0 vblank='+str(field),text))
        actual=list(map(int,state[-1]))if state else []
        passed=result.returncode==77 and clean and actual[:3]==[16,choice,route['expected_stage']]
        record={**route,'route_passed':passed,'exit_status':result.returncode,'actual_state':actual,'visual_review_pending':True}
        if passed:
            im=Image.open(capture);assert im.size==(512,224);path=OUT/f'{choice:02}.png';im.save(path)
            record.update(capture=path.name,sha256=hashlib.sha256(path.read_bytes()).hexdigest())
        return record
    records=[]
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for f in as_completed([pool.submit(run,r)for r in plan]):
            record=f.result();records.append(record)
            report=dict(routes_passed=sum(r['route_passed']for r in records),completed=len(records),total=len(plan),
                visual_review_pending=True,windows_gpu_execution=False,records=sorted(records,key=lambda r:r['choice']))
            (OUT/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
            print(json.dumps(dict(completed=len(records),total=len(plan),choice=record['choice'],passed=record['route_passed'],actual=record['actual_state'])),flush=True)
    for start in range(0,len(records),8):
        page=sorted(records,key=lambda r:r['choice'])[start:start+8];sheet=Image.new('RGB',(1536,1840),(11,14,18));draw=ImageDraw.Draw(sheet)
        for n,r in enumerate(page):
            x=n%2*768;y=n//2*460
            draw.text((x+8,y+5),f"MAX / stage choice {r['choice']:02} / stage ID {r['expected_stage']:02} / developer reference",fill='white')
            if r['route_passed']:sheet.paste(Image.open(OUT/r['capture']).resize((768,432),Image.Resampling.NEAREST),(x,y+28))
        sheet.save(OUT/f'review_{start//8+1}.png')
    return 0 if all(r['route_passed']for r in records)else 1

if __name__=='__main__':raise SystemExit(main())
