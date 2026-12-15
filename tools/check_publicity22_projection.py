#!/usr/bin/env python3
"""Reopened background task: original per-plane composition and scanout phase."""
import argparse,json,os,shutil,subprocess,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def env():return dict(os.environ,LD_LIBRARY_PATH='/tmp/alpha-publicity-validation:/tmp/alpha-naomi-graphics/sysroot/usr/lib/x86_64-linux-gnu',VK_DRIVER_FILES='/tmp/alpha-naomi-graphics/sysroot/usr/share/vulkan/icd.d/lvp_icd.json',LP_NUM_THREADS='4')
def main():
 p=argparse.ArgumentParser();p.add_argument('--run',action='store_true');a=p.parse_args();work=ROOT/'build/publicity22';work.mkdir(exist_ok=True)
 if a.run:
  for n in range(13):
   folder=work/f'live-stage{n}';folder.mkdir(exist_ok=True)
   c=[str(ROOT/'build/publicity_native/AlphaPublicity'),'--headless','--script','--frames','6500','--game',str(ROOT/'recovery/publicity/sfzch.zip'),'--region','usa','--aspect','16:9','--filter','nearest','--capture-native','--capture-dir',str(folder),'--preferences',str(folder/'preferences'),'--review-stage',str(n),'--review-two-player','--review-corners','--review-trace',str(folder/'trace.txt'),'--review-records',str(folder/'records')]
   start=time.monotonic()
   with(folder/'console.log').open('w')as f:subprocess.run(c,env=env(),stdout=f,stderr=subprocess.STDOUT,check=True)
   shutil.copyfile(ROOT/'build/publicity_native/logs/AlphaPublicity.log',folder/'Native_Run.log')
   assert 'PUBLICITY_COMPLETE frames=6500 main_interpreted=0 sound_interpreted=0'in(folder/'Native_Run.log').read_text()
   assert(folder/'trace.txt').read_bytes()==(ROOT/f'build/publicity20/valid-after-stage{n}/trace.txt').read_bytes()
   for path in folder.glob('*.png'):
    if int(path.stem.rsplit('_',1)[1])not in [4000,5000]:path.unlink()
   print(json.dumps(dict(stage=n,original_game_and_audio_fields_exact=6500,seconds=round(time.monotonic()-start,2))),flush=True)
if __name__=='__main__':main()
