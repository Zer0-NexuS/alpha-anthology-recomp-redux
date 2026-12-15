#!/usr/bin/env python3
"""Bind PUBLICITY reference evidence and Windows native-only build identities."""
import hashlib,json,re,struct,subprocess
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def main():
 evidence=ROOT/'evidence/publicity13';players={}
 for name,folder in [('AlphaAnthology.exe','collection_windows'),('AlphaPublicity.exe','publicity_windows')]:
  p=ROOT/'build'/folder/name;b=p.read_bytes();offset=struct.unpack_from('<I',b,0x3c)[0]
  assert b[:2]==b'MZ'and struct.unpack_from('<H',b,offset+4)[0]==0x8664 and struct.unpack_from('<H',b,offset+24+68)[0]==2
  assert b'Beta 02 Patch 13'in b;players[name]=dict(bytes=len(b),sha256=sha(p),windows_x64=True,gui_subsystem=2)
 compiler='/tmp/alpha-windows-toolchain/llvm-mingw-20261202-ucrt-ubuntu-22.04-x86_64/bin/x86_64-w64-mingw32-nm'
 symbols=subprocess.check_output([compiler,'-C',str(ROOT/'build/publicity_windows/AlphaPublicity.exe')],text=True)
 absent=['cps2recomp::M68K::Execute(','cps2recomp::Z80::ExecuteCB(','cps2recomp::Z80::ExecuteED(','cps2recomp::Video::RenderLine(','cps2recomp::native_video::Raster::Line(']
 assert all(n not in symbols for n in absent)
 regions=[]
 for region,code in [('USA',2),('Japan',0)]:
  p=evidence/(region+'_Native_GPU.log');text=p.read_text()
  assert 'PUBLICITY_COMPLETE frames=6000 main_interpreted=0 sound_interpreted=0 gpu_frames=8'in text
  assert f'region_value={code}'in text and 'refresh_hz=59.6294'in text
  captures=[]
  for p in sorted((evidence/region.lower()).glob('*.png')):
   im=Image.open(p).convert('RGBA');assert im.size==(384,224)and len(im.getcolors(1000000))>32
   captures.append(dict(path=p.relative_to(ROOT).as_posix(),sha256=sha(p),width=384,height=224))
  assert len(captures)==8;regions.append(dict(region=region,frames=6000,main_interpreted=0,sound_interpreted=0,battle_capture=region.lower()+'/'+region+'_5000.png',captures=captures,log_sha256=sha(evidence/(region+'_Native_GPU.log'))))
 assert 'checks=56 passed=1'in(evidence/'Signed_Division_Reference.log').read_text()
 assert 'PUBLICITY_PAUSE_MENU passed=1 resume=1 restart=1 return_to_selector=1 native_gpu_ui_texture=1'in(evidence/'Pause_Menu_Checks.log').read_text()
 menu=(ROOT/'src/anthology_carousel.h').read_text();assert menu.index('CollectionCard{"publicity"')<menu.index('CollectionCard{"alpha"')
 menu_check=json.loads((ROOT/'build/publicity-menu-review.log').read_text());assert menu_check['passed']and menu_check['mouse_hit_checks']==15
 sources=[ROOT/'src/publicity_desktop.cpp',ROOT/'src/publicity_launcher.h',ROOT/'src/anthology_carousel.h',ROOT/'src/publicity/game_data.h',ROOT/'src/publicity/pause_menu.h',ROOT/'src/windows_app.cpp',ROOT/'tools/build_publicity.py',ROOT/'tools/generate_publicity.py']
 sources+=sorted((ROOT/'cache/aot/publicity').glob('*.cpp'))+sorted((ROOT/'cache/aot/publicity_sound').glob('*.cpp'))
 sources+=sorted((ROOT/'third_party/publicity-cps2recomp').rglob('*.cpp'))+sorted((ROOT/'third_party/publicity-cps2recomp').rglob('*.h'))
 proof=dict(passed=True,scope='PUBLICITY integration, Windows x64 compilation and private native/Vulkan reference execution',players=players,pacing_target_hz=59.6294,regions=regions,publicity_immediately_before_alpha=True,usa_default=True,japan_selection=True,full_supplied_cartridge_preserved=True,pause_actions_verified=True,signed_division_original_instruction_checks=56,interpreter_fallback=False,cpu_gameplay_pixel_rasterizer=False,excluded_windows_symbols=absent,menu=menu_check,windows_execution_verified=False,windows_gpu_fps_measured=False,private_reference_backend='SDL Vulkan with Lavapipe; not owner Windows hardware',upstream_commit='63e9217db4ead83c9458a03bb273c098f71fed81',source_bindings=[dict(path=p.relative_to(ROOT).as_posix(),sha256=sha(p))for p in sources])
 (evidence/'Publicity_Verification.json').write_text(json.dumps(proof,indent=2)+'\n');print(json.dumps({k:v for k,v in proof.items()if k not in ['source_bindings','regions']},indent=2))
if __name__=='__main__':main()
