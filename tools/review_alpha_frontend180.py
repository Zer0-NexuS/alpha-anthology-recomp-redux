"""Private Alpha original-menu frontend warm/cold validation; no Windows runtime claim."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
from build_cache_guard import verify_link
ROOT=Path(__file__).resolve().parents[1]
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('phase',choices=['warm','cold']);p.add_argument('--profile',required=True);p.add_argument('--game',choices=['alpha','gold','alpha2','zero2alpha','alpha3','upper','hyper','gemfighter'],default='alpha');p.add_argument('--output',type=Path);p.add_argument('--seed-upper-legacy',action='store_true');p.add_argument('--seed-upper-policy-off',action='store_true');a=p.parse_args()
    if not a.profile.replace('-','').replace('_','').isalnum():raise ValueError('Invalid private profile name')
    if a.seed_upper_policy_off and a.game in {'alpha3','upper'}:
        raise ValueError('Use the shared-title OFF seed only for Alpha/Alpha2/Gold/Zero2Alpha; owned-title legacy seeds belong to the isolation runner')
    exe=ROOT/'build/collection_review_native/AlphaAnthology';receipt=verify_link(exe)
    out=(a.output or ROOT/'evidence/alpha180'/('Frontend'if a.game=='alpha'else'Regression/'+a.game)).resolve();out.mkdir(parents=True,exist_ok=True);profile=ROOT/'build/private_profiles'/a.profile
    if a.phase=='warm':profile.mkdir(parents=True,exist_ok=False)
    elif not profile.is_dir():raise ValueError('Cold verification requires the matching completed warm profile')
    if a.seed_upper_legacy or a.seed_upper_policy_off:
        if a.phase!='warm'or(a.seed_upper_legacy and(a.game!='upper'or a.seed_upper_policy_off)):raise ValueError('Invalid private save seed')
        resident=(ROOT/'cache/menu/native-options/resident.module').read_bytes();image=bytearray(resident[0xd010:0x10010])
        if a.seed_upper_legacy:image[0x33c]=6;image[0x1cac]=7
        payload=(bytes([1,0,0,0])+image)if a.seed_upper_policy_off else bytes(image)
        header=bytearray(80);header[:8]=b'AANOPT01';header[8]=2 if a.seed_upper_policy_off else 1;header[12:16]=len(payload).to_bytes(4,'little');header[16:48]=hashlib.sha256(resident).digest();header[48:80]=hashlib.sha256(payload).digest();seed=bytes(header)+payload
        target=profile/'data/NativeRecomp/AlphaAnthology/anthology-native-options.dat';target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(seed);(out/('Upper_Applied_OFF_Startup_Seed.dat'if a.seed_upper_policy_off else'Upper_Legacy_Startup_Seed.dat')).write_bytes(seed)
    if a.game=='gemfighter':subprocess.run([sys.executable,str(ROOT/'tools/stage_gemfighter_menu184.py')],check=True)
    if a.game=='hyper':subprocess.run([sys.executable,str(ROOT/'tools/stage_hyper_menu183.py')],check=True)
    if a.game=='upper':subprocess.run([sys.executable,str(ROOT/'tools/stage_upper_menu182.py')],check=True)
    env=os.environ.copy();env.update(SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',ALPHA_LOG_DIR=str(out/('logs-'+a.profile+'-'+a.phase)),XDG_DATA_HOME=str(profile/'data'),XDG_CONFIG_HOME=str(profile/'config'))
    data_key='alpha2gold'if a.game=='gold'else a.game
    command=[str(exe),'--data',str(ROOT/'build/runtime'/data_key),'--capture',str(out),'--check-native-'+a.game+'-options'+('-cold'if a.phase=='cold'else'')]
    proof={'executable':str(exe),'sha256':hashlib.sha256(exe.read_bytes()).hexdigest(),'size':exe.stat().st_size,'receipt_verified':True,'profile':str(profile),'phase':a.phase,'command':command,'environment':{k:env[k]for k in ['SDL_VIDEODRIVER','SDL_RENDER_DRIVER','SDL_AUDIODRIVER','ALPHA_LOG_DIR','XDG_DATA_HOME','XDG_CONFIG_HOME']},'private_diagnostic':True,'windows_runtime_verified':False}
    with (out/('Alpha_Frontend_'+a.phase+'.log')).open('w')as log:
        r=subprocess.Popen(command,env=env,stdout=log,stderr=subprocess.STDOUT,cwd=ROOT)
        while r.poll()is None:
            try:
                mappings=Path('/proc')/str(r.pid)/'maps'
                if mappings.exists():(out/('Alpha_Frontend_'+a.phase+'_Maps.txt')).write_text(mappings.read_text())
                r.wait(timeout=0.25)
            except subprocess.TimeoutExpired:pass
    proof['returncode']=r.returncode;proof['passed']=r.returncode==0
    (out/('Alpha_Frontend_'+a.phase+'_Receipt.json')).write_text(json.dumps(proof,indent=2)+'\n')
    print((out/('Alpha_Frontend_'+a.phase+'.log')).read_text()[-16000:]);sys.exit(r.returncode)
if __name__=='__main__':main()
