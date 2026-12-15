#!/usr/bin/env python3
"""Check early Start skips return to wide presentation policy, without GPU claims."""
import hashlib,json,os,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 work=ROOT/'build/saturn_gpu_stream_mednafen_gpu';exe=work/'stream-check_final09'
 if not exe.is_file():raise SystemExit('Run final09 command checks first')
 sequence=work/'early-skip-inputs.txt';events=[]
 for field in [1,120,180,240,300,360,420,480,540,600]:
  events += [f'{field*478660-70980} 0008 0000',f'{(field+2)*478660-70980} 0000 0000']
 sequence.write_text('\n'.join(events)+'\n');layout=work/'early-skip-layout.json';layout.unlink(missing_ok=True)
 env={k:v for k,v in os.environ.items() if not k.startswith('ALPHA_')};env.update(ALPHA_LAYOUT_REPORT=str(layout),ALPHA_CANVAS_WIDTH='512')
 cpus=sorted(os.sched_getaffinity(0))[:4]
 run=subprocess.run([str(exe),str(ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd'),str(sequence),str(1200*478660-70980)],capture_output=True,text=True,env=env,preexec_fn=lambda:os.sched_setaffinity(0,cpus))
 (ROOT/'evidence/saturn_intro_early_skip.log').write_text(run.stdout+run.stderr)
 rows=[json.loads(l) for l in run.stdout.splitlines() if l.startswith('{')]
 if run.returncode or len(rows)!=1 or not layout.exists():raise SystemExit('Early skip command replay failed')
 d=rows[0];policy=json.loads(layout.read_text());changes=policy['scene_transitions']
 report=dict(passed=d['passed'] and changes[0]['raster_intro'] and not changes[-1]['raster_intro'] and changes[-1]['field']<800,fields=d['fields'],layout=policy,executable_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),gpu_execution_tested=False,scope='Actual early Start input replay through cold game execution; verifies aspect policy handoff, not Windows GPU pixels')
 (ROOT/'evidence/saturn_intro_early_skip.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));raise SystemExit(0 if report['passed'] else 1)
if __name__=='__main__':main()
