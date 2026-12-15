#!/usr/bin/env python3
"""Cold VS stage trials for every retained fighter; original controller input."""
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import subprocess
ROOT=Path(__file__).resolve().parents[1]
WORK=ROOT/'build/saturn_stage_matrix'
def main():
    cases=json.loads((ROOT/'reference/saturn_vs_roster_grid.json').read_text())['cases']
    exe=ROOT/'build/saturn_gpu_stream_mednafen_gpu/stream-check_stage_matrix'
    sources={p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest()for p in ['src/saturn/gpu_canvas.cpp','src/saturn/viewport.c','src/saturn/battle_layout.h','src/saturn/shaders/vdp2.hlsl','reference/saturn_camera_bounds.json']}
    (WORK/'stage-binary-sources.json').write_text(json.dumps(dict(sources=sources,binary_sha256=hashlib.sha256(exe.read_bytes()).hexdigest()),indent=2)+'\n')
    def run(case):
        directory=WORK/case['name'].lower();directory.mkdir(exist_ok=True)
        events={401:(8,0),403:(0,0),493:(8,0),495:(0,0),745:(32,0),747:(0,0),751:(4,0),753:(0,0)}
        clock=1100
        for button in [32]*case['row']+[128]*case['col']:
            events[clock]=(button,0);events[clock+2]=(0,0);clock+=8
        for field in [1300,1360,1420,1660]:events[field]=(4,4);events[field+2]=(0,0)
        events.update({2900:(128,128),3800:(0,0),4000:(64,64),5000:(0,0)})
        inputs=directory/'inputs.txt';inputs.write_text(''.join(f'{f*478660-70980} {a:04x} {b:04x}\n'for f,(a,b)in sorted(events.items())))
        env={**os.environ,'ALPHA_TRANSLATION_PACK':str(ROOT/'data/saturn/english-3.0b.apatch'),
            'ALPHA_TRANSLATION_CACHE':str(ROOT/'build/saturn_translation/verified.cache'),
            'ALPHA_GPU_OPS':str(directory),'ALPHA_RENDER_DUMP':str(directory),'ALPHA_VDP2_CAPTURE':str(directory),
            'ALPHA_RENDER_FIELDS':'1250,2700,3600,4900','ALPHA_CHARACTER_TRACE':'1','ALPHA_CAMERA_STATS':'1'}
        with (directory/'check.log').open('w') as log:
            result=subprocess.run([str(exe),str(ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd'),str(inputs),str(5100*478660-70980)],env=env,cwd=ROOT,stdout=log,stderr=log)
        return dict(name=case['name'],returncode=result.returncode)
    results=[]
    with concurrent.futures.ThreadPoolExecutor(max_workers=4)as pool:
        for future in concurrent.futures.as_completed([pool.submit(run,c)for c in cases]):
            row=future.result();results.append(row);print(json.dumps(row),flush=True)
    (WORK/'stage-runs.json').write_text(json.dumps(results,indent=2)+'\n')
    if any(r['returncode']for r in results):raise SystemExit(1)
if __name__=='__main__':main()
