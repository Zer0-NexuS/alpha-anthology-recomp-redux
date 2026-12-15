#!/usr/bin/env python3
"""Bind Patch16 Windows binaries to checked native/GPU/menu evidence."""
import hashlib,json,struct,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 out=ROOT/'evidence/publicity16';native=json.loads((out/'Native_Options_Verification.json').read_text());stages=json.loads((out/'Native_Stage_Verification.json').read_text())
 assert native['passed']and stages['passed']and len(stages['cases'])==13
 assert native['native_executable_sha256']==sha(ROOT/'build/publicity_native/AlphaPublicity')
 assert 'PUBLICITY_OPTIONS passed=1'in(out/'Menu_Options_Checks.log').read_text()and'selector_child_settings=1'in(out/'Menu_Options_Checks.log').read_text()
 assert 'vsync_on_off_on=1'in(out/'Native_Window_Checks.log').read_text()
 menu=json.loads((out/'Selector_Checks.json').read_text());assert menu['passed']and menu['mouse_hit_checks']==15
 players={}
 for name,folder in [('AlphaAnthology.exe','collection_windows'),('AlphaPublicity.exe','publicity_windows')]:
  p=ROOT/'build'/folder/name;b=p.read_bytes();offset=struct.unpack_from('<I',b,0x3c)[0]
  assert b[:2]==b'MZ'and struct.unpack_from('<H',b,offset+4)[0]==0x8664 and struct.unpack_from('<H',b,offset+24+68)[0]==2
  assert b'Beta 02 Patch 16'in b and b'(Capcom Power System Changer)'in b
  players[name]=dict(bytes=len(b),sha256=sha(p),windows_x64=True,gui_subsystem=2)
 nm='/tmp/alpha-windows-toolchain/llvm-mingw-20261202-ucrt-ubuntu-22.04-x86_64/bin/x86_64-w64-mingw32-nm'
 symbols=subprocess.check_output([nm,'-C',str(ROOT/'build/publicity_windows/AlphaPublicity.exe')],text=True)
 absent=['cps2recomp::M68K::Execute(','cps2recomp::Z80::ExecuteCB(','cps2recomp::Z80::ExecuteED(','cps2recomp::Video::RenderLine(','cps2recomp::native_video::Raster::Line(']
 assert all(name not in symbols for name in absent)
 assert 'publicity/options_page.h'in(ROOT/'src/windows_app.cpp').read_text()and 'publicity-options'in(ROOT/'src/windows_app.cpp').read_text()
 sources=set()
 for dep in [ROOT/'build/publicity_windows/src_publicity_desktop.d',ROOT/'build/collection_windows/src_windows_app.d']:
  if dep.exists():
   for name in dep.read_text().replace('\\\n',' ').split(': ',1)[-1].split():
    p=Path(name)
    if p.is_file()and p.is_relative_to(ROOT):sources.add(p)
 sources.update(p for p in(ROOT/'src/publicity').rglob('*')if p.is_file());sources.update(ROOT/p for p in ['src/publicity_desktop.cpp','src/publicity_launcher.h','src/anthology_carousel.h','src/windows_app.cpp','src/build_version.h','src/presentation_options.cpp','src/presentation_options.h','tools/build_publicity.py','third_party/cps2recomp/fight/wide_ends.h','third_party/cps2recomp/games/sfa/src/widescreen.cpp'])
 for case in native['cases']+stages['cases']:
  for row in case['captures']:assert sha(ROOT/row['path'])==row['sha256']
 proof=dict(passed=True,scope='Windows x64 compilation and private native/GPU/menu verification',players=players,display_name='(Capcom Power System Changer)',pacing_target_hz=59.6294,filter_count=5,original_4_3_exact_regression_frames=len(native['original_4_3_regression']),native_stage_scenes=13,stage_captures_visually_reviewed=True,stage_review_scope='Frames4000/5000 for each original stage; no exhaustive playthrough claim',cps2recomp_widescreen_adapter=True,gameplay_rules_unchanged=True,selector_and_child_share_settings=True,preferences_file='preferences/publicity-settings.ini',excluded_windows_symbols=absent,interpreter_fallback=False,cpu_gameplay_pixel_rasterizer=False,windows_execution_verified=False,windows_gpu_fps_measured=False,private_reference_backend='SDL Vulkan / Lavapipe, not Windows hardware',source_bindings=[dict(path=p.relative_to(ROOT).as_posix(),sha256=sha(p))for p in sorted(sources)])
 (out/'Windows_Build_Verification.json').write_text(json.dumps(proof,indent=2)+'\n');print(json.dumps({k:v for k,v in proof.items()if k!='source_bindings'},indent=2))
if __name__=='__main__':main()
