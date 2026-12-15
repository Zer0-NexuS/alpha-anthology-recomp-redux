#!/usr/bin/env python3
"""Cold native-game stage sweeps and actual GPU captures; not Windows FPS evidence."""
import argparse,hashlib,json,os,shutil,subprocess,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def env():
 return dict(os.environ,LD_LIBRARY_PATH='/tmp/alpha-publicity-validation:/tmp/alpha-naomi-graphics/sysroot/usr/lib/x86_64-linux-gnu',VK_DRIVER_FILES='/tmp/alpha-naomi-graphics/sysroot/usr/share/vulkan/icd.d/lvp_icd.json',LP_NUM_THREADS='4')
def main():
 p=argparse.ArgumentParser();p.add_argument('--binary',type=Path,required=True);p.add_argument('--set',choices=['before','after'],required=True);p.add_argument('--first',type=int,default=0);p.add_argument('--last',type=int,default=12);a=p.parse_args()
 binary=a.binary.resolve();work=ROOT/'build/publicity20';rows=[]
 for n in range(a.first,a.last+1):
  folder=work/f'valid-{a.set}-stage{n}';folder.mkdir(parents=True,exist_ok=True)
  command=[str(binary),'--headless','--script','--frames','6500','--game',str(ROOT/'recovery/publicity/sfzch.zip'),'--region','usa','--aspect','16:9','--filter','nearest','--capture-native','--capture-dir',str(folder),'--preferences',str(folder/'preferences'),'--review-stage',str(n),'--review-two-player','--review-corners','--review-trace',str(folder/'trace.txt')]
  if a.set=='after':command+=['--review-records',str(folder/'records')]
  t=time.monotonic()
  with(folder/'console.log').open('w')as f:subprocess.run(command,env=env(),stdout=f,stderr=subprocess.STDOUT,check=True,cwd=ROOT)
  shutil.copyfile(binary.parent/'logs/AlphaPublicity.log',folder/'Native_Run.log')
  assert 'PUBLICITY_COMPLETE frames=6500 main_interpreted=0 sound_interpreted=0' in(folder/'Native_Run.log').read_text()
  trace=(folder/'trace.txt').read_text().splitlines();assert len(trace)==6500
  battle=[list(map(int,l.split()[2:]))for l in trace[3300:]]
  assert all(r[3]==n and r[4:]==[0,0]for r in battle)
  assert min(r[0]for r in battle)==min(r[1]for r in battle) and max(r[0]for r in battle)==max(r[2]for r in battle)
  for image in folder.glob('*.png'):
   if int(image.stem.rsplit('_',1)[1])not in [4000,5000]:image.unlink()
  row=dict(stage=n,seconds=round(time.monotonic()-t,3),command=command,trace_sha256=hashlib.sha256((folder/'trace.txt').read_bytes()).hexdigest(),original_main_and_sound_native=True,cold_run=True)
  (folder/'Run.json').write_text(json.dumps(row,indent=2)+'\n');rows.append(row);print(json.dumps({k:v for k,v in row.items()if k!='command'}),flush=True)
 (work/f'{a.set}-runs.json').write_text(json.dumps(rows,indent=2)+'\n')
if __name__=='__main__':main()
