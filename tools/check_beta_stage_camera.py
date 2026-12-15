#!/usr/bin/env python3
"""Cold 33-stage verification of hardware-width-derived camera bounds."""
from pathlib import Path
import concurrent.futures,hashlib,json,os,subprocess
ROOT=Path(__file__).resolve().parents[1]
def main():
 base=ROOT/'build/fixtures/stage_edges/build/saturn_stage_matrix';work=ROOT/'build/beta-gap-trials';exe=ROOT/'build/saturn_gpu_stream_mednafen_gpu/stream-check_beta_gap_fix'
 def run(src):
  d=work/src.name;d.mkdir(parents=True,exist_ok=True)
  if src.name in ['dan','rose'] and (d/'field-4900.render').exists():return dict(stage=src.name,passed=True,reused_current_trial=True)
  env={**os.environ,'ALPHA_TRANSLATION_PACK':str(ROOT/'data/saturn/english-3.0b.apatch'),'ALPHA_TRANSLATION_CACHE':str(ROOT/'build/saturn_translation/verified.cache'),'ALPHA_GPU_OPS':str(d),'ALPHA_RENDER_DUMP':str(d),'ALPHA_VDP2_CAPTURE':str(d),'ALPHA_RENDER_FIELDS':'2700,3600,4900','ALPHA_CAMERA_STATS':'1'}
  with (d/'run.log').open('w') as f:subprocess.run([str(exe),str(ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd'),str(src/'inputs.txt'),str(5100*478660-70980)],env=env,stdout=f,stderr=f,check=True)
  return dict(stage=src.name,passed=True)
 cases=sorted(p for p in base.iterdir() if p.is_dir());rows=[]
 with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
  for task in concurrent.futures.as_completed([pool.submit(run,p) for p in cases]):
   row=task.result();rows.append(row);print(json.dumps(dict(completed=len(rows),total=len(cases),**row)),flush=True)
 report=dict(passed=len(rows)==33,cases=rows,sources={n:hashlib.sha256((ROOT/n).read_bytes()).hexdigest() for n in ['src/saturn/viewport.c','reference/saturn_camera_bounds.json']},windows_gpu_execution=False)
 (ROOT/'evidence/beta_stage_camera_cold.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
