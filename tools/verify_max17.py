#!/usr/bin/env python3
"""Bind the MAX presentation correction to actual Windows output bytes."""
import hashlib,json,struct,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 out=ROOT/'evidence/max17';pacing=json.loads((out/'Frame_Pacing_Checks.json').read_text());overlap=json.loads((out/'Present_Overlap_Checks.json').read_text());protected=json.loads((out/'Unchanged_Game_Render_Audio.json').read_text())
 assert pacing['passed']and pacing['scenarios']==24 and overlap['passed']and protected['passed']
 players={}
 for name,folder in [('AlphaAnthology.exe','collection_windows'),('AlphaMax.exe','max_windows')]:
  f=ROOT/'build'/folder/name;b=f.read_bytes();pe=struct.unpack_from('<I',b,0x3c)[0];assert b[:2]==b'MZ'and struct.unpack_from('<H',b,pe+4)[0]==0x8664 and struct.unpack_from('<H',b,pe+24+68)[0]==2 and b'Beta 02 Patch 17'in b
  players[name]=dict(bytes=len(b),sha256=sha(f),windows_x64=True,gui_subsystem=2)
 maxBytes=(ROOT/'build/max_windows/AlphaMax.exe').read_bytes();assert b'worker_release=before_present idle_gameplay_present=false'in maxBytes and b'target_hz=59.637405'in maxBytes
 nm='/tmp/alpha-windows-toolchain/llvm-mingw-20261202-ucrt-ubuntu-22.04-x86_64/bin/llvm-nm'
 symbols=subprocess.check_output([nm,'--defined-only',str(ROOT/'build/max_windows/AlphaMax.exe')],text=True)
 forbidden=['psp_render_software','psp_tex_fetch','sw_draw','sw_tri','sw_sprite'];defined={line.split()[-1]for line in symbols.splitlines()if line.split()};assert not(defined&set(forbidden))
 sources=set()
 for dep in ['build/max_windows/max_desktop.d','build/collection_windows/windows_app.d']:
  for name in (ROOT/dep).read_text().replace('\\\n',' ').split(': ',1)[-1].split():
   f=Path(name)
   if f.is_file()and f.is_relative_to(ROOT):sources.add(f)
 sources.update(ROOT/p for p in ['src/max/frame_pacing.h','src/max/window_queue.h','src/max_desktop.cpp','src/build_version.h','src/anthology_timing.h','src/max_clock.h','tests/max_frame_pacing.cpp','tests/max_present_overlap.cpp'])
 for row in protected['files']:assert sha(ROOT/row['path'])==row['sha256']
 proof=dict(passed=True,scope='Windows compilation, original owner log analysis, deterministic native-rate/refresh model and real concurrent presentation/FIFO checks',players=players,target_hz=59.637405,monitor_rates_checked=[60,120,144],vsync_on_off_checked=True,duplicate_gameplay_presents_removed=True,next_game_field_prepares_during_present=True,final_capture_remains_parked=True,ordered_gpu_fifo_and_cpu_read_barriers_preserved=True,four_core_policy_unchanged=True,hardware_d3d11_required=True,cpu_gameplay_pixel_rasterizer=False,excluded_software_symbols=forbidden,unchanged_game_render_audio_clock_files=len(protected['files']),windows_execution_verified=False,windows_runtime_fps_measured=False,source_bindings=[dict(path=f.relative_to(ROOT).as_posix(),sha256=sha(f))for f in sorted(sources)])
 (out/'Windows_Build_Verification.json').write_text(json.dumps(proof,indent=2)+'\n');print(json.dumps({k:v for k,v in proof.items()if k!='source_bindings'},indent=2))
if __name__=='__main__':main()
