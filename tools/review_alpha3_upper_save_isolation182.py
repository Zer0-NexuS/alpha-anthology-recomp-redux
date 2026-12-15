"""Private actual frontend Alpha3/Upper isolation checks in fresh/cold processes."""
import argparse,hashlib,json,os,subprocess,sys
from pathlib import Path
from build_cache_guard import verify_link
from verified_module import ROOT

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('phase',choices=['warm','cold']);p.add_argument('--profile',required=True);p.add_argument('--game',choices=['alpha3','upper'],default='alpha3');p.add_argument('--output',type=Path,required=True);p.add_argument('--legacy-seed',action='store_true');a=p.parse_args()
 if not a.profile.replace('-','').replace('_','').isalnum():raise ValueError('Invalid private profile')
 profile=ROOT/'build/private_profiles'/a.profile;out=a.output.resolve();out.mkdir(parents=True,exist_ok=True)
 if a.phase=='warm':profile.mkdir(parents=True,exist_ok=False)
 elif not profile.is_dir():raise ValueError('Cold check requires matching completed warm profile')
 if a.legacy_seed:
  if a.phase!='warm':raise ValueError('Legacy seed requires new warm profile')
  resident=(ROOT/'cache/menu/native-options/resident.module').read_bytes();image=bytearray(resident[0xd010:0x10010]);image[0x33c]=5;image[0xf5c]=3
  header=bytearray(80);header[:8]=b'AANOPT01';header[8]=1;header[12:16]=len(image).to_bytes(4,'little');header[16:48]=hashlib.sha256(resident).digest();header[48:80]=hashlib.sha256(image).digest();seed=bytes(header)+image
  target=profile/'data/NativeRecomp/AlphaAnthology/anthology-native-options.dat';target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(seed);(out/'Legacy_Shared_Original.dat').write_bytes(seed)
  ids=['right','left','down','up','lp','mp','hp','lk','mk','hk','start','coin'];schema=14695981039346656037
  for name in ids:
   for b in name.encode()+b'\0':schema=((schema^b)*1099511628211)&((1<<64)-1)
  keys=[[79,80,81,82,29,27,6,25,5,17,40,229],[7,4,22,26,24,12,18,13,14,15,43,225]];pads=[(3,3),(3,2),(3,1),(3,0),(0,2),(0,3),(0,9),(0,0),(0,1),(0,10),(0,6),(0,4)]
  text=f'RHK_INPUT 1\nSCHEMA {schema}\nDEADZONE 16000\n'+''.join(f'BIND {player} {n} {keys[player][n]} {pads[n][0]} {pads[n][1]}\n'for player in range(2)for n in range(12))
  (target.parent/'controllers.ini').write_text(text);(out/'Legacy_12_Action_Controllers.ini').write_text(text)
  presentation='ALPHA6\n0 0 0 90 0 1 1 0 1 35 1 1920 1080\n';(target.parent/'settings.ini').write_text(presentation);(out/'Legacy_Presentation.ini').write_text(presentation)
 exe=ROOT/'build/collection_review_native/AlphaAnthology';r=verify_link(exe)
 subprocess.run([sys.executable,str(ROOT/'tools/stage_upper_menu182.py')],check=True)
 env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_RENDER_DRIVER':'software','SDL_AUDIODRIVER':'dummy','ALPHA_LOG_DIR':str(out/('logs-'+a.game+'-'+a.phase)),'XDG_DATA_HOME':str(profile/'data'),'XDG_CONFIG_HOME':str(profile/'config')}
 command=[str(exe),'--data',str(ROOT/'build/runtime'/a.game),'--capture',str(out),'--check-alpha3-upper-save-isolation'+('-cold'if a.phase=='cold'else'')]
 with(out/(a.game+'_'+a.phase+'.log')).open('w')as f:run=subprocess.run(command,stdout=f,stderr=subprocess.STDOUT,env=env)
 legacy_exact=True
 if(out/'Legacy_Shared_Original.dat').exists():
  base=profile/'data/NativeRecomp/AlphaAnthology'
  for actual,saved in [('anthology-native-options.dat','Legacy_Shared_Original.dat'),('controllers.ini','Legacy_12_Action_Controllers.ini'),('settings.ini','Legacy_Presentation.ini')]:legacy_exact&=(base/actual).read_bytes()==(out/saved).read_bytes()
  legacy_exact&=not(base/'controllers-before-extra-buttons.ini').exists()
 if not legacy_exact:raise ValueError('Legacy inputs changed during constructor/import/switch/cold verification')
 proof={'legacy_input_bytes_exact':legacy_exact,'phase':a.phase,'game':a.game,'profile':str(profile),'artifact_sha256':r['artifact_sha256'],'current_link_verified_before_run':True,'command':command,'returncode':run.returncode,'passed':run.returncode==0,'private_software':True,'Windows_runtime':False};(out/(a.game+'_'+a.phase+'_Receipt.json')).write_text(json.dumps(proof,indent=2)+'\n');print((out/(a.game+'_'+a.phase+'.log')).read_text()[-3500:]);sys.exit(run.returncode)
if __name__=='__main__':main()
