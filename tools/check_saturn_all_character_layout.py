#!/usr/bin/env python3
"""Cold controller-driven roster captures; no saved CPU state or game pokes."""
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[1]
WORK=ROOT/'build/saturn_all_character_layout'

def main():
    WORK.mkdir(exist_ok=True)
    exe=ROOT/'build/saturn_gpu_stream_mednafen_gpu/stream-check_all_character_layout'
    with (WORK/'build.log').open('w') as log:
        subprocess.run(['python3',str(ROOT/'tools/check_saturn_gpu_stream.py'),
            '--mednafen-cpu','--fields','1','--scene-capture','--report-tag','all_character_layout'],
            cwd=ROOT,stdout=log,stderr=log,check=True)
    sources={p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in
        ['src/saturn/gpu_canvas.cpp','src/saturn/select_layout.h','src/saturn/story_layout.h','tests/saturn_gpu_stream.cpp']}
    (WORK/'binary-sources.json').write_text(json.dumps(dict(sources=sources,binary_sha256=hashlib.sha256(exe.read_bytes()).hexdigest()),indent=2)+'\n')
    cases=json.loads((WORK/'cases.json').read_text())
    def run(case):
        directory=WORK/case['name'].lower()
        env={**os.environ,'ALPHA_TRANSLATION_PACK':str(ROOT/'data/saturn/english-3.0b.apatch'),
            'ALPHA_TRANSLATION_CACHE':str(ROOT/'build/saturn_translation/verified.cache'),
            'ALPHA_GPU_OPS':str(directory),'ALPHA_RENDER_DUMP':str(directory),
            'ALPHA_VDP2_CAPTURE':str(directory),'ALPHA_RENDER_FIELDS':'1400,1800,2200'}
        with (directory/'check.log').open('w') as log:
            result=subprocess.run([str(exe),str(ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd'),
                str(directory/'inputs.txt'),str(2300*478660-70980)],cwd=ROOT,env=env,stdout=log,stderr=log)
        return dict(name=case['name'],returncode=result.returncode)
    results=[]
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        futures=[pool.submit(run,c) for c in cases]
        for future in concurrent.futures.as_completed(futures):
            row=future.result();results.append(row);print(json.dumps(row),flush=True)
    (WORK/'runs.json').write_text(json.dumps(results,indent=2)+'\n')
    if any(r['returncode'] for r in results):raise SystemExit(1)

if __name__=='__main__':main()
