#!/usr/bin/env python3
"""Bind native game, VMU, shader reference and Windows build evidence honestly."""
import hashlib,json,re,shutil
from pathlib import Path
from package_beta_patch import windows
ROOT=Path(__file__).resolve().parents[1]
def sha(p):
 with p.open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()
def read(p):return json.loads(p.read_text())
def replay(p):
 text=p.read_text();m=re.search(r'DREAMCAST_NATIVE_END frames=(\d+) renders=(\d+) arm_compiled=(\d+) arm_interpreted=(\d+) faults=(\d+)',text);assert m,p
 result=dict(zip(['fields','renders','arm_compiled','arm_interpreted','faults'],map(int,m.groups())));result['audio_sha256']=re.search(r'audio_sha256=([0-9a-f]{64})',text)[1];assert result['arm_interpreted']==result['faults']==0;return result
def main():
 w=ROOT/'build/dreamcast_native';out=ROOT/'evidence/dreamcast';out.mkdir(exist_ok=True)
 full=replay(w/'final-gpu.log');current=replay(w/'final-cpu-regression.log');assert full==current and full['fields']==10000 and full['renders']==9972
 assert 'graphics=1 Windows_execution=false'in(w/'final-gpu.log').read_text()
 player=read(ROOT/'evidence/dreamcast_windows_build.json');binding=read(out/'windows_source_binding.json');exe=Path(player['executable']);windows(exe)
 assert player['passed']and sha(exe)==player['sha256']==binding['windows_executable_sha256']and binding['passed']
 assert player['translation_units']==binding['source_units']and player['application_roles']==4 and player['target_hz']==60
 assert not player['bios_file_required']and not player['interpreter_fallback']and not player['cpu_texture_decoder']and not player['cpu_pixel_rasterizer']
 for rel,digest in binding['files'].items():assert sha(ROOT/rel)==digest,rel
 selector=ROOT/'build/collection_windows/AlphaAnthology.exe';windows(selector);assert b'Beta 02 Patch 09'in selector.read_bytes()
 assert 'Ultimate Street Fighter Alpha Anthology is an unofficial, non-commercial fan project.'in(ROOT/'src/startup_sequence.h').read_text()
 proofs={}
 for name in ['module_bank_checks','native_vmu_write','vms_native_reload','vmu_format_checks','legacy_save_conversion','custom_registration','naomi_vmu_interop']:
  row=read(out/(name+'.json'));assert row.get('passed',row.get('native_game_wrote',False)),name;proofs[name]=row
 assert proofs['native_vmu_write']['cold_reload_verified']and proofs['custom_registration']['custom_entries']
 for source,name in [('startup-check.log','startup-check.log'),('menu-check.log','menu-check.log'),('final-gpu.log','full_shader_replay.log'),('final-cpu-regression.log','current_native_replay.log'),('entry04.log','entry_registration.log'),('convert02.log','legacy_conversion.log'),('naomi-interop.log','naomi_interop.log')]:shutil.copyfile(w/source,out/name)
 for name in ['startup-check.log','menu-check.log']:assert read(out/name)['passed']
 original_build=read(w/'final-gpu-build.json');current_build=read(ROOT/'build/dreamcast_session_replay/build.json');current_objects={r['source']:r for r in current_build['objects']};common=[]
 for old in original_build['objects']:
  if old['source'].startswith('tests/'):continue
  now=current_objects[old['source']];assert old['sha256']==now['sha256'],old['source'];common.append(old['source'])
 report=dict(passed=True,build='Beta 02 Patch 09 — Dreamcast integration',windows_executable_sha256=player['sha256'],selector_executable_sha256=sha(selector),windows_source_units=binding['source_units'],native_battle=full,current_native_matches_full_shader_run=True,unchanged_shader_run_core_objects=len(common),additional_static_exports=read(ROOT/'cache/aot/dreamcast_zero3ms/exports-module.json')['new_functions'],custom_registration_verified=True,legacy_conversion_verified=True,naomi_matching_save_recognized=True,application_roles=4,target_hz=60.0,default_filter='SHARP BILINEAR',bios_file_required=False,interpreter_fallback=False,cpu_pixel_rasterizer=False,windows_execution_verified=False,measured_windows_fps=None,all_roster_gameplay_certified=False,native_widescreen_implemented=False,rollback_implemented=False,scope='Windows PE and linked source/object verification, native game/save/interop execution and private production-HLSL reference rendering. Private sparse menu captures do not establish complete GPU gameplay; reference rendering is not Windows hardware FPS.')
 (out/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
