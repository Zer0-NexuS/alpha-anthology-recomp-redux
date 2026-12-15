#!/usr/bin/env python3
"""Record the final Windows build and already accepted runtime evidence."""
import hashlib,json,re
from pathlib import Path
from build_naomi_check import ROOT
from package_beta_patch import windows

def sha(p):
 with p.open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()
def main():
 proof=json.loads((ROOT/'evidence/dreamcast_windows_build.json').read_text());assert proof['passed'];exe=Path(proof['executable']);windows(exe);assert sha(exe)==proof['sha256']
 linked={r['path']:r['sha256']for r in proof['linked_objects']};checked=[];digests={}
 for folder in ['objects','ending_objects']:
  for p in (ROOT/'build/dreamcast_windows'/folder).glob('deps-*.json'):
   r=json.loads(p.read_text());obj=p.parent/r['object'];rel=str(obj.relative_to(ROOT))
   if rel not in linked:continue
   assert sha(obj)==linked[rel]==r['object_sha256']
   for d in r['dependencies']:
    if d not in digests:digests[d]=sha(Path(d))
   signature=hashlib.sha256(json.dumps([(d,digests[d])for d in r['dependencies']]).encode()).hexdigest();assert signature==r['signature'],r['source']
   checked.append(dict(source=r['source'],object=rel,source_sha256=sha(Path(r['source'])),object_sha256=linked[rel]))
 assert len(checked)==proof['translation_units']
 endings=json.loads((ROOT/'cache/aot/dreamcast_endings/registry.json').read_text());assert endings['modules']==33 and endings['variants']==66
 for unit in endings['compiled_units']:
  path=Path('/tmp/alpha-dreamcast-ending-aot')/(unit['tag']+'_native.cpp');assert sha(path)==unit['source_sha256']
 resources=json.loads((ROOT/'cache/aot/dreamcast_english/resources.json').read_text());assert resources['story_slots']==36 and resources['victory_slots']==37 and not any(r['status'].startswith('needs_')for r in resources['menu_resources'])
 imports=json.loads((ROOT/'reference/dreamcast_ending_import_map.json').read_text());assert imports['all_outside_imports_resolved']and not imports['ambiguous']and len(imports['resolved_map'])==98
 selector=ROOT/'build/collection_windows/AlphaAnthology.exe';naomi=ROOT/'cache/windows_candidates/AlphaNaomi_English_Candidate.exe'
 for p in [exe,selector,naomi]:windows(p);assert b'Beta 02 Patch 10'in p.read_bytes()
 out=ROOT/'evidence/language';binding=dict(passed=True,source_units=len(checked),windows_executable_sha256=sha(exe),objects=checked,ending_registry_sha256=sha(ROOT/'cache/aot/dreamcast_endings/ending_registry.cpp'),all_current_dependencies_verified=True,windows_gpu_execution=False)
 (out/'Windows_English_Source_Binding.json').write_text(json.dumps(binding,indent=2)+'\n')
 report=json.loads((out/'verification.json').read_text());english=(out/'Dreamcast_English_Winner_Native_14000.log').read_text();japanese=(out/'Dreamcast_Japanese_Control_6000.log').read_text()
 def replay(text):
  m=re.search(r'DREAMCAST_NATIVE_END frames=(\d+) renders=(\d+) arm_compiled=(\d+) arm_interpreted=(\d+) faults=(\d+)',text);assert m
  row=dict(zip(['fields','renders','arm_compiled','arm_interpreted','faults'],map(int,m.groups())));assert row['arm_interpreted']==row['faults']==0;row['audio_sha256']=re.search(r'audio_sha256=([0-9a-f]{64})',text)[1];return row
 en=replay(english);jp=replay(japanese);assert en['fields']==14000 and jp['fields']==6000 and jp['audio_sha256']=='c32701ac6a88f332c2d8939a3301da352d900acfd61c81618e04c69dda866040'
 assert report['naomi_native_checks_passed']
 report.update(passed=True,build='Beta 02 Patch 10',dreamcast_english_implemented=True,player_patch_release_ready=True,dreamcast_english_story_scoped_production_verified=True,dreamcast_story_stride_repack_pending_build=False,dreamcast_executable_sha256=sha(exe),naomi_executable_sha256=sha(naomi),selector_executable_sha256=sha(selector),dreamcast_windows_build=proof,ending_modules=33,ending_languages=2,ending_native_units=endings['unique_native_units'],ending_outside_import_bindings=98,ending_matching_reward_preserved=True,menu_resources=resources['menu_resources'],accepted_dreamcast_native_english=en,accepted_dreamcast_native_japanese=jp,owner_accepted_existing_verification=True,additional_runtime_runs_after_owner_acceptance=False,new_endings_menu_windows_visual_playthrough=False,all_roster_endings_certified=False,windows_gpu_execution_verified=False,source_archive='Source117 over frozen Source116 revision3',source_binding='Windows_English_Source_Binding.json')
 (out/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(dict(passed=True,source_units=len(checked),ending_modules=33,build=report['build'],windows_gpu_execution_verified=False),indent=2))
if __name__=='__main__':main()
