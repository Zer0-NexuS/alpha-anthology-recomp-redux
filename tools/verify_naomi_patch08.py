#!/usr/bin/env python3
"""Bind the performance repair to native/audio/render and Windows build proof."""
import hashlib,json,re,shutil,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def result(p):return json.loads(next(s for s in reversed(p.read_text().splitlines())if s.startswith('{')))
def main():
 out=ROOT/'evidence/naomi_patch08';work=ROOT/'build/naomi_perf'
 inputs=json.loads((out/'run_inputs.json').read_text())
 for name,digest in inputs['sources'].items():
  if sha(ROOT/name)!=digest:raise ValueError('Source changed during acceptance: '+name)
 exe=ROOT/'build/naomi_session_replay/session-replay'
 if sha(exe)!=inputs['test_binary_sha256']:raise ValueError('Replay executable changed during acceptance')
 symbols=subprocess.check_output(['nm','--defined-only','--demangle',str(exe)],text=True)
 prohibited=[r'dream::devinterp::',r'dream::sh4::decode\(',r'Arm7::step\(',r'Arm7::fetch\(',r'Arm7::execute\(']
 if any(re.search(s,symbols)for s in prohibited):raise ValueError('CPU decoder in native acceptance')
 baseline=result(work/'baseline.log');ram=result(work/'direct-ram.log');final=result(work/'final-profile.log')
 for name,row in [('direct-ram',ram),('final-profile',final)]:
  for key in ['fields','renders','audio_frames','left_nonzero','right_nonzero','audio_sha256','vram_packet_bytes']:
   if row[key]!=baseline[key]:raise ValueError('Native profile output changed: '+key)
  native_end=re.search(r'NAOMI_NATIVE_END frames=(\d+) renders=(\d+) arm_compiled=(\d+) arm_interpreted=(\d+) faults=(\d+)',(work/(name+'.log')).read_text())
  if not native_end or int(native_end[3])!=291173844 or int(native_end[4])or int(native_end[5]):raise ValueError('Native CPU profile execution differs')
 rendered=result(work/'rendered.log');text=(work/'rendered.log').read_text()
 end=re.search(r'NAOMI_NATIVE_END frames=(\d+) renders=(\d+) arm_compiled=(\d+) arm_interpreted=(\d+) faults=(\d+)',text)
 if not rendered['passed']or rendered['frames']!=6000 or not end or int(end[4])or int(end[5]):raise ValueError('Production replay failed')
 for key in ['audio_frames','left_nonzero','right_nonzero']:
  if rendered[key]!=baseline[key]:raise ValueError('Rendered audio counters changed: '+key)
 compared=[]
 for frame in [1800,2100,2700,3300,3500]:
  current=work/f'rendered/frame-{frame}.rgba';old=ROOT/f'build/naomi_session_replay/final/frame-{frame}.rgba'
  if current.read_bytes()!=old.read_bytes():raise ValueError('Production image changed: '+str(frame))
  compared.append(dict(frame=frame,sha256=sha(current),byte_identical_to_patch07=True))
 windows=json.loads((ROOT/'evidence/naomi_windows_build.json').read_text());player=ROOT/'build/naomi_windows/AlphaNaomi.exe'
 if not windows['passed']or sha(player)!=windows['sha256']or windows['interpreter_fallback']or windows['bios_file_required']:raise ValueError('Windows native build failed')
 rows=[];digests={}
 for index in (ROOT/'build/naomi_windows/objects').glob('deps-*.json'):
  row=json.loads(index.read_text())
  for d in row['dependencies']:
   if d not in digests:digests[d]=sha(Path(d))
  signature=hashlib.sha256(json.dumps([(d,digests[d])for d in row['dependencies']]).encode()).hexdigest()
  if signature!=row['signature']or sha(index.parent/row['object'])!=row['object_sha256']:raise ValueError('Player dependency changed: '+row['source'])
  rows.append(row['source'])
 if len(rows)!=windows['translation_units']:raise ValueError('Player unit count changed')
 for name in ['memory-check','feedback-check','presentation-check']:
  r=json.loads((work/(name+'.json')).read_text())
  if not r['passed']:raise ValueError('Adapter/filter check failed: '+name)
  shutil.copyfile(work/(name+'.json'),out/(name+'.json'))
 if not json.loads((out/'sharp_filter.json').read_text())['passed']:raise ValueError('Sharp filter review failed')
 shutil.copyfile(ROOT/'evidence/naomi_windows_build.json',out/'windows_build.json')
 for name in ['baseline','direct-ram','final-profile','rendered']:shutil.copyfile(work/(name+'.log'),out/(name+'.log'))
 report=dict(passed=True,build='Beta 02 Patch 08 / NAOMI',baseline_cpu_profile=baseline,ram_cpu_profile=ram,final_cpu_profile=final,
  cpu_wall_throughput_increase_percent=(final['max_native_fields_per_second']/baseline['max_native_fields_per_second']-1)*100,
  ordered_cpu_time_reduction_percent=(1-final['ordered_cpu_seconds']/baseline['ordered_cpu_seconds'])*100,
  production_replay=rendered,compiled_arm_instructions=int(end[3]),interpreted_sh4_instructions=0,interpreted_arm_instructions=int(end[4]),hardware_faults=int(end[5]),
  scene_comparisons=compared,windows_executable_sha256=windows['sha256'],windows_source_units_verified=len(rows),
  persistent_save_bytes=(work/'rendered/naomi-upper.save').stat().st_size,application_roles=4,target_hz=59.637405,default_filter='SHARP BILINEAR',
  cpu_decoder_fallback=False,cpu_pixel_fallback=False,windows_execution_verified=False,
  scope='Developer native CPU profile and production HLSL reference replay. Profile throughput is not Windows game FPS. D3D11 readback reuse and VSync overlap compile verified; actual Windows performance still requires owner run.')
 if report['persistent_save_bytes']!=128:raise ValueError('Native save size changed')
 (out/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items()if k not in ['scene_comparisons','baseline_cpu_profile','ram_cpu_profile','final_cpu_profile']},indent=2))
if __name__=='__main__':main()
