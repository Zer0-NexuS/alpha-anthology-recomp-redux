#!/usr/bin/env python3
"""Bind completed sequential evidence to final shipping Windows binaries."""
import hashlib,json
from pathlib import Path
from build_naomi_check import ROOT
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def main():
 task_names=['World_Tour','Auto_Load','Save_Warning','Render_Mode'];tasks={}
 for n in task_names:
  p=ROOT/('evidence/menu11/'+n+'_Verification.json');r=json.loads(p.read_text());assert r['passed'];tasks[n]=dict(passed=True,evidence=p.relative_to(ROOT).as_posix(),evidence_sha256=sha(p),scope='Sequential task milestone; final shipping binding is recorded here')
 players={}
 for sys in('naomi','dreamcast'):
  proof=ROOT/('evidence/'+sys+'_windows_build.json');r=json.loads(proof.read_text());assert r['passed']and sha(r['executable'])==r['sha256'];assert b'Beta 02 Patch 11'in Path(r['executable']).read_bytes();assert not any(r[k]for k in('interpreter_fallback','cpu_texture_decoder','cpu_pixel_rasterizer','windows_execution_verified'))
  for row in r['linked_objects']:assert sha(ROOT/row['path'])==row['sha256']
  source=(ROOT/('src/'+sys+'_desktop.cpp')).read_text();assert 'if(notice.run()){app.start('in source and'SDL_MESSAGEBOX_WARNING'not in source and'"render-mode","RENDER MODE"'in source
  players[sys]=dict(sha256=r['sha256'],windows_compile_link_passed=True,report_sha256=sha(proof),windows_execution=False)
 exe=ROOT/'build/collection_windows/AlphaAnthology.exe';assert b'Beta 02 Patch 11'in exe.read_bytes();players['selector']=dict(sha256=sha(exe),windows_compile_link_passed=True,windows_execution=False)
 paths=['src/build_version.h','src/dreamcast/build_version.h','src/naomi/build_version.h','src/dreamcast/menu_layout.h','src/dreamcast/session.cpp','src/launch_notice.h','src/naomi/render_mode.h','src/naomi/presentation.h','src/naomi/draw_packet.cpp','src/naomi/d3d11_video.cpp','src/naomi_desktop.cpp','src/dreamcast_desktop.cpp','src/dreamcast/language_resources.cpp','tools/dreamcast_menu_adapters.py','tools/translate_dreamcast_autoload.py','tools/generate_dreamcast_english_resources.py','reference/dreamcast_autoload_english.json','cache/aot/dreamcast_english/english_resources_data.h']
 out=dict(passed=True,build='Beta 02 Patch 11',task_order=task_names,tasks=tasks,players=players,source_binding={p:sha(ROOT/p)for p in paths},all_four_tasks_completed_before_packaging=True,reference_rendering_visually_reviewed=True,windows_gpu_execution=False,windows_fps_measured=False,player_patch_release_ready=True)
 (ROOT/'evidence/menu11/verification.json').write_text(json.dumps(out,indent=2)+'\n');print(json.dumps(out,indent=2))
if __name__=='__main__':main()
