#!/usr/bin/env python3
"""Reproducible private native/GPU checks; not Windows performance evidence."""
import argparse,hashlib,json,os,shutil,subprocess
from pathlib import Path
import numpy as np
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'evidence/publicity16'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def env():
 e=dict(os.environ,LD_LIBRARY_PATH='/tmp/alpha-publicity-validation:/tmp/alpha-naomi-graphics/sysroot/usr/lib/x86_64-linux-gnu',VK_DRIVER_FILES='/tmp/alpha-naomi-graphics/sysroot/usr/share/vulkan/icd.d/lvp_icd.json',LP_NUM_THREADS='4');return e
def run(name,region='usa',aspect='16:9',filter='nearest',frames=6000,extra=()):
 folder=OUT/name;folder.mkdir(parents=True,exist_ok=True)
 command=[str(ROOT/'build/publicity_native/AlphaPublicity'),'--headless','--script','--frames',str(frames),'--game',str(ROOT/'recovery/publicity/sfzch.zip'),'--region',region,'--aspect',aspect,'--filter',filter,'--capture-native','--capture-dir',str(folder),'--preferences',str(ROOT/'build/publicity16/preferences'/name),*extra]
 with (folder/'console.log').open('w')as f:subprocess.run(command,env=env(),stdout=f,stderr=subprocess.STDOUT,check=True,cwd=ROOT)
 shutil.copyfile(ROOT/'build/publicity_native/logs/AlphaPublicity.log',folder/'Native_Run.log')
 log=(folder/'Native_Run.log').read_text();assert f'PUBLICITY_COMPLETE frames={frames} main_interpreted=0 sound_interpreted=0'in log
 # Keep the inspected frames, rather than duplicate common boot captures for
 # every stage/filter case. The run log still covers the complete native run.
 keep={4000,5000}if name.startswith('stage-')else{5000}if name.startswith('filter-')else{2200,2400}if name=='two-player'else None
 if keep is not None:
  for image in folder.rglob('*.png'):
   if int(image.stem.rsplit('_',1)[-1])not in keep:image.unlink()
 result=dict(case=name,region=region,aspect=aspect,filter=filter,frames=frames,main_interpreted=0,sound_interpreted=0,private_gpu_reference=True,windows_execution=False,command=command,log_sha256=sha(folder/'Native_Run.log'),captures=[dict(path=p.relative_to(ROOT).as_posix(),bytes=p.stat().st_size,sha256=sha(p),size=Image.open(p).size)for p in sorted(folder.rglob('*.png'))])
 print(json.dumps({k:v for k,v in result.items()if k not in {'command','captures'}}),flush=True);return result
def main():
 p=argparse.ArgumentParser();p.add_argument('--run',action='store_true');p.add_argument('--stages',action='store_true');a=p.parse_args();OUT.mkdir(parents=True,exist_ok=True)
 record=OUT/'Native_Options_Verification.json'
 if a.run:
  cases=[run('usa-original',aspect='4:3'),run('usa-wide'),run('japan-original',region='japan',aspect='4:3'),run('japan-wide',region='japan'),run('two-player',frames=2400,extra=['--review-two-player'])]
  cases += [run('filter-'+f,filter=f,frames=5000)for f in ['normal2x','bilinear','sharp','crt']]
  regression=[]
  for region in ['usa','japan']:
   prefix='USA'if region=='usa'else'Japan'
   for f in [1500,2000,2200,2400,3000,4000,5000,6000]:
    old=ROOT/f'evidence/publicity13/{region}/{prefix}_{f}.png';now=OUT/f'{region}-original/native/{prefix}_{f}.png'
    assert np.array_equal(np.array(Image.open(old)),np.array(Image.open(now)))
    regression.append(dict(region=region,frame=f,original_pixels_unchanged=True))
  images={f:np.array(Image.open(OUT/('usa-wide'if f=='nearest'else'filter-'+f)/'USA_5000.png').convert('RGB'))for f in ['nearest','normal2x','bilinear','sharp','crt']}
  assert np.array_equal(images['nearest'],images['normal2x'])
  delta={f:int(np.count_nonzero(np.any(im!=images['nearest'],axis=2)))for f,im in images.items()}
  assert delta['bilinear']>delta['sharp']>0 and delta['crt']>0
  assert np.max(images['crt'].astype(int)-images['nearest'].astype(int))<=1
  native=np.array(Image.open(OUT/'usa-wide/native/USA_5000.png').convert('RGB'));ys=((np.arange(1080)+.5)*224/1080).astype(int);xs=((np.arange(1920)+.5)*512/1920).astype(int)
  assert np.array_equal(images['nearest'],native[ys[:,None],xs[None,:]])
  report=dict(passed=True,scope='Private native CPU and Vulkan GPU image checks; not Windows execution/FPS proof',native_executable_sha256=sha(ROOT/'build/publicity_native/AlphaPublicity'),cases=cases,original_4_3_regression=regression,filter_changed_pixels=delta,nearest_preserves_full_source=True,normal2x_is_exact_pixel_doubling=True,bilinear_smoother_than_sharp=True,crt_darkens_source=True,windows_execution_verified=False)
  record.write_text(json.dumps(report,indent=2)+'\n')
 if a.stages:
  cases=[run('stage-'+str(n),frames=5000,extra=['--review-stage',str(n)])for n in range(13)]
  report=dict(passed=True,scope='Private native stage selection and GPU captures; stage numbers follow the original table',cases=cases,windows_execution_verified=False)
  (OUT/'Native_Stage_Verification.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
