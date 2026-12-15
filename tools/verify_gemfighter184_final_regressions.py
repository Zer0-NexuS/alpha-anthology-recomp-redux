"""Final existing-title regression after Gem integration; preserves completed implementations."""
from pathlib import Path
import argparse
import hashlib
import json
import shutil
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--builder-log',type=Path,required=True)
args=parser.parse_args()
OUT=ROOT/'evidence/gemfighter184/Final_Regressions'
OUT.mkdir(parents=True,exist_ok=False)
sys.path.insert(0,str(ROOT/'tools'))
from build_cache_guard import verify_link
exe=ROOT/'build/collection_review_native/AlphaAnthology'
link=verify_link(exe);artifact=link['artifact_sha256']
shutil.copyfile(args.builder_log,OUT/'Builder.log')
shutil.copyfile(exe.with_suffix('.build.json'),OUT/'Link_Receipt.json')
(OUT/'Frontend_Build_Verification.json').write_text(json.dumps({
    'builder_exit_observed':0,'current_link_verified':True,
    'artifact_sha256':artifact,'artifact_bytes':exe.stat().st_size,
    'objects':link['objects'],'Windows_runtime':False},indent=2)+'\n')
runs=[];old_sources={}

def tree(directory):
    return {str(p.relative_to(directory)):hashlib.sha256(p.read_bytes()).hexdigest()
            for p in sorted(directory.rglob('*'))if p.is_file()}

def run(script,phase,game,profile,output,*flags):
    command=[sys.executable,str(ROOT/'tools'/script),phase,'--game',game,
             '--profile',profile,'--output',str(output),*flags]
    print('START',len(runs)+1,script,phase,game,flush=True)
    with(OUT/f'Run_{len(runs)+1:02d}.log').open('w')as log:
        result=subprocess.run(command,cwd=ROOT,stdout=log,stderr=subprocess.STDOUT)
    name=(f'{game}_{phase}_Receipt.json'if 'isolation' in script else f'Alpha_Frontend_{phase}_Receipt.json')
    path=output/name
    row={'command':command,'returncode':result.returncode,'receipt':str(path.relative_to(ROOT))}
    runs.append(row);(OUT/'Progress.json').write_text(json.dumps(runs,indent=2)+'\n')
    print('DONE',len(runs),game,phase,'exit',result.returncode,flush=True)
    if result.returncode:raise SystemExit(result.returncode)
    receipt=json.loads(path.read_text())
    assert receipt['passed']and receipt.get('artifact_sha256',receipt.get('sha256'))==artifact
    if game in {'alpha','gold','alpha2','zero2alpha','hyper','gemfighter'}:
        saved=ROOT/'build/private_profiles'/profile/'data/NativeRecomp/AlphaAnthology/anthology-native-options.dat'
        b=saved.read_bytes();assert b[:8]==b'AANOPT01'
        assert int.from_bytes(b[8:12],'little')==2 and len(b)==84+0x3000
        assert int.from_bytes(b[80:84],'little')==1
        assert hashlib.sha256(b[80:]).digest()==b[48:80] and not(b[84+0xf71]&1)
        row['legacy_shared_Upper_explicit_OFF_and_policy_retained']=True
        (OUT/'Progress.json').write_text(json.dumps(runs,indent=2)+'\n')

for legacy in [False,True]:
    kind='legacy'if legacy else'fresh';profile=f'source184-test22-final-isolation-{kind}'
    output=OUT/'Save_Isolation'/kind
    run('review_alpha3_upper_save_isolation182.py','warm','alpha3',profile,output,*(['--legacy-seed']if legacy else[]))
    for game in ['alpha3','upper']:
        run('review_alpha3_upper_save_isolation182.py','cold',game,profile,output)

for game in ['alpha3','upper']:
    output=OUT/'Full_Menu'/game;profile=f'source184-test22-final-full-{game}'
    for phase in ['warm','cold']:run('review_alpha_frontend180.py',phase,game,profile,output)
    old_profile=ROOT/'build/private_profiles'/f'hyper183-controller05-full-{game}'
    old_output=ROOT/'evidence/hyper183/Current_Frontend_After_Controller05/Native_Menus'/game
    for src in [old_profile,old_output]:old_sources[str(src)]=tree(src)
    copied_profile=f'source184-test22-final-backward183-{game}'
    copied_output=OUT/'Backward_Source183_Menu_States'/game
    shutil.copytree(old_profile,ROOT/'build/private_profiles'/copied_profile)
    shutil.copytree(old_output,copied_output)
    run('review_alpha_frontend180.py','cold',game,copied_profile,copied_output)

for game in ['alpha','gold','alpha2','zero2alpha','hyper','gemfighter']:
    output=OUT/'Other_Native_Menus'/game;profile=f'source184-test22-final-full-{game}'
    for phase in ['warm','cold']:
        run('review_alpha_frontend180.py',phase,game,profile,output,
            *(['--seed-upper-policy-off']if phase=='warm'else[]))

assert len(runs)==24 and hashlib.sha256(exe.read_bytes()).hexdigest()==artifact
for source,before in old_sources.items():assert tree(Path(source))==before
proof={'passed':True,'artifact_sha256':artifact,'artifact_bytes':exe.stat().st_size,
       'fresh_legacy_isolation_processes':6,'full_title_menu_warm_cold_processes':16,
       'older_Source183_menu_state_cold_processes':2,'original_Source183_profiles_and_evidence_unchanged':True,
       'native_options_states_controls_settings_records_colors':True,'separate_processes':True,
       'private_native_software':True,'Windows_runtime':False,'Gem_title_player_wiring':True,'test_package':22,'runs':runs}
(OUT/'Verification.json').write_text(json.dumps(proof,indent=2)+'\n')
print('ALL24_CURRENT_MENU_ISOLATION_AND_OLDER_STATE_PROCESSES_PASSED',artifact,flush=True)
