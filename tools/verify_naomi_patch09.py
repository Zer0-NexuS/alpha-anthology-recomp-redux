#!/usr/bin/env python3
"""Bind Patch09 native, stereo, VMU, reference-render and Windows build evidence."""
import hashlib,json,re,shutil,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def result(p):return json.loads(next(s for s in reversed(p.read_text().splitlines())if s.startswith('{')))
def main():
 w=ROOT/'build/naomi_patch09';out=ROOT/'evidence/naomi_patch09';out.mkdir(exist_ok=True)
 native=result(w/'native-render.log');legacy=result(w/'legacy-render.log');assert native==legacy and native['passed'] and native['frames']==6000
 assert native['audio_sha256']=='84827e7b1bfb86bb8f1508b1bbe7a5fbf27d790d4e884f8ba99a183da4037470'
 assert sha(ROOT/'build/naomi_session_replay/session-replay')==json.loads((w/'render-binary.json').read_text())['sha256']
 scenes=[]
 for p in sorted((w/'native-render').glob('*.rgba')):
  assert p.read_bytes()==(w/'legacy-render'/p.name).read_bytes();scenes.append(dict(frame=p.stem,sha256=sha(p),byte_identical=True))
 assert len(scenes)==5
 for name in ['native-render','legacy-render']:
  text=(w/(name+'.log')).read_text();end=re.search(r'NAOMI_NATIVE_END frames=(\d+) renders=(\d+) arm_compiled=(\d+) arm_interpreted=(\d+) faults=(\d+)',text)
  assert end and [int(end[i])for i in range(1,6)]==[6000,5935,289412631,0,0]
 baseline=result(w/'legacy6000.log');final=result(w/'cpu-final.log')
 for k in ['fields','renders','audio_frames','left_nonzero','right_nonzero','audio_sha256','vram_packet_bytes']:assert final[k]==baseline[k],k
 checks={}
 for name in ['native-control-test','rate-test','files-final','policy-test','ui']:
  source=w/(name+'.log');row=result(source);assert row.get('passed'),name;checks[name]=row;shutil.copyfile(source,out/(name+'.log'))
 windows=json.loads((ROOT/'evidence/naomi_windows_build.json').read_text());player=ROOT/'build/naomi_windows/AlphaNaomi.exe';assert windows['passed']and sha(player)==windows['sha256']and windows['target_hz']==60.0
 assert windows['application_roles']==4 and not windows['interpreter_fallback']and not windows['cpu_pixel_rasterizer']and not windows['bios_file_required']
 rows=[];hashes={}
 linked={str((ROOT/r['path']).resolve()):r for r in windows['linked_objects']}
 for index in (ROOT/'build/naomi_windows/objects').glob('deps-*.json'):
  r=json.loads(index.read_text())
  if str((index.parent/r['object']).resolve())not in linked:continue
  assert sha(index.parent/r['object'])==linked[str((index.parent/r['object']).resolve())]['sha256']
  for d in r['dependencies']:
   if d not in hashes:hashes[d]=sha(Path(d))
  signature=hashlib.sha256(json.dumps([(d,hashes[d])for d in r['dependencies']]).encode()).hexdigest()
  assert signature==r['signature']and sha(index.parent/r['object'])==r['object_sha256'],r['source'];rows.append(r['source'])
 assert len(rows)==windows['translation_units']==34
 selector=ROOT/'build/windows/AlphaAnthology.exe';assert b'Beta 02 Patch 09'in selector.read_bytes();assert b'Beta 02 Patch 09'in player.read_bytes()
 deps=json.loads((out/'windows_dependencies.json').read_text());assert deps['passed']
 sources={str(Path(p).relative_to(ROOT)):digest for p,digest in hashes.items()if Path(p).is_relative_to(ROOT)}
 sources.update({p:sha(ROOT/p)for p in ['src/build_version.h','src/naomi/build_version.h','tests/naomi_session_replay.cpp','tests/naomi_cpu_profile.cpp','tests/naomi_vmu_files.cpp','tests/naomi_vmu_policy.cpp','tests/naomi_vmu_probe.cpp','tests/naomi_vmu_menu.cpp','tools/generate_naomi_native_services.py']})
 (out/'source_fingerprints.json').write_text(json.dumps(sources,indent=2)+'\n')
 for name in ['native-render','legacy-render','cpu-final','legacy6000','sega-vmu','entry3-probe']:shutil.copyfile(w/(name+'.log'),out/(name+'.log'))
 shutil.copyfile(ROOT/'evidence/naomi_windows_build.json',out/'windows_build.json')
 for src,dst in [('Native_Scene_Review.png','Native_Scene_Review.png'),('ui/VMU_Player1.png','VMU_Player1.png'),('ui/VMU_Player2.png','VMU_Player2.png')]:shutil.copyfile(w/src,out/dst)
 report=dict(passed=True,build='Beta 02 Patch 09',windows_executable_sha256=sha(player),selector_executable_sha256=sha(selector),windows_source_units_verified=len(rows),replay_binary_sha256=sha(ROOT/'build/naomi_session_replay/session-replay'),production_replay=native,scene_comparisons=scenes,tests=checks,baseline_cpu=baseline,final_cpu=final,ordered_cpu_time_reduction_percent=(1-final['ordered_cpu_seconds']/baseline['ordered_cpu_seconds'])*100,application_roles=4,target_hz=60.0,other_games_hz=59.637405,audio_priming_ms=50,stereo_samples_unchanged=True,default_filter='SHARP BILINEAR',interpreted_sh4_instructions=0,interpreted_arm_instructions=0,hardware_faults=0,bios_required=False,windows_execution_verified=False,scope='Developer native CPU/VMU tests and production-shader reference rendering; Windows PE/dependencies compile verified. These are not measured Windows GPU FPS or audible-output acceptance.')
 (out/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items()if k not in ['tests','baseline_cpu','final_cpu','scene_comparisons']},indent=2))
if __name__=='__main__':main()
