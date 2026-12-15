#!/usr/bin/env python3
"""Package the bounded Saturn correction, with no game data or HYPER music."""
from pathlib import Path
import hashlib,json,zipfile,subprocess,re
ROOT=Path(__file__).resolve().parents[1]
def sha(data):return hashlib.sha256(data).hexdigest()
def read(name):return json.loads((ROOT/'evidence'/name).read_text())
subprocess.run(['python3',str(ROOT/'tools/precompile_saturn_shaders.py'),'--check'],check=True)
build=read('saturn_windows_build.json');exe=ROOT/build['binary']
if not build['windows_x64'] or not build['gui_subsystem'] or not build['cpu_rasterizer_absent'] or not build['direct3d11_hardware_required'] or build['cpu_backend']!='mednafen' or sha(exe.read_bytes())!=build['sha256']:raise SystemExit('Verified GPU-only Windows build required')
checks=['saturn_mednafen_meter_regression.json', 'saturn_gpu_capture.json', 'saturn_title_layout_shader.json', 'saturn_mode_menu_layout.json', 'saturn_mode_menu_cold_check.json', 'saturn_presentation_sm5.json', 'saturn_mode_startup_fixture.json', 'saturn_precompiled_sources.json', 'saturn_precompiled_pixels.json', 'saturn_compiled_sprite_sampling.json', 'saturn_grid_sampling.json', 'saturn_gpu_startup_cache.json', 'saturn_translation_patch.json', 'saturn_translation_native_reads.json', 'anthology_menu_review.json', 'saturn_all_stage_edges.json', 'saturn_update15_scene_replays.json', 'saturn_update15_flow.json']
reports={name:read(name) for name in checks}
# Current replays supersede the earlier whole-file compatibility bridge.
# Older proof files remain historical; their claims are not restamped.
inputs=json.loads((ROOT/'build/saturn_windows_mednafen/BUILD_INPUTS.json').read_text())
for obj in inputs['objects'].values():
 for row in obj['inputs']:
  source=Path(row['path'])
  if not source.is_file() or sha(source.read_bytes())!=row['sha256']:raise SystemExit('Windows build dependency changed: '+str(source))
if reports['saturn_compiled_sprite_sampling.json']['bytecode_sha256']!=sha((ROOT/'cache/saturn/shaders/vdp1.cso').read_bytes()):raise SystemExit('Sprite bytecode changed after exact sampling checks')
if reports['saturn_precompiled_pixels.json']['bytecode_sha256']!=sha((ROOT/'cache/saturn/shaders/vdp2.cso').read_bytes()):raise SystemExit('Background bytecode changed after sampling checks')
if reports['saturn_presentation_sm5.json']['bytecode_sha256']!=sha((ROOT/'cache/saturn/shaders/presentation.cso').read_bytes()):raise SystemExit('Presentation bytecode changed after sampling checks')
for name,report in reports.items():
 if not report['passed']:raise SystemExit('Verification failed: '+name)
 for source,digest in report.get('sources',{}).items():
  if sha((ROOT/source).read_bytes())!=digest:
   raise SystemExit('Verified source changed without a fresh regression: '+source)
readme="""SATURN GPU UPDATE 15 / DIAGNOSTIC 20

Extract into the existing anthology folder, replacing matching files.
Keep the installed SDL3.dll, other menu files, and your game file.
Run AlphaSaturn_GPU_Update15.exe. Its window and error dialogs identify
Update 15. AlphaSaturn.exe and AlphaSaturn_GPU_Test.exe have identical bytes.
The game file is recognized by its internal disc header, not its filename.
No BIOS, disc images or HYPER music are included.

THIS IS A CORRECTION CANDIDATE, NOT THE COMPLETED COLLECTION.
Windows hardware execution and visual acceptance remain pending.

CURRENT CORRECTIONS
- All 33 Arcade roster paths: settled portrait groups retain their full art
  at their respective edges; the scrolling banner rows keep their height.
- Story frame extensions apply to every character and palette, including
  later pages. The original central portraits, text and panels retain size.
- Main battle-camera boundaries retain the authored stage world. Only the
  distant backdrop uses proportional cover; fighters and foreground artwork
  retain size. Both camera ends checked on all 33 home-stage paths.
- Health-meter backing uses its interior two-column checker rather than
  portrait-border colours. Original end decorations move with portraits.
- ROUND backing and FIGHT/KO ribbons reach the wider canvas edges without
  stretching their lettering. Super-meter groups retain complete caps when
  switching 16:9 -> 4:3 -> 16:9.
- Map foreground keeps its original right clip, hiding the sprites that the
  original game deliberately parks beyond that edge. Its background is wide.
- The final intro/title logo shot uses one canvas through the transition.
  The logo keeps fixed size/position; the original flash and gradual palette
  fade fill that canvas. Checked in both 16:9 and 4:3. Earlier intro shots
  retain the requested 4:3 presentation, even with widescreen selected.
- Shared win/lose quote decorations and continue backings use the wider
  canvas. English/Japanese Sakura quote references and six continue frames
  checked; complete roster outcome acceptance is still pending.
- Retains full VS portrait/name groups and A-/X-/V-ISM decorative wipes.
- English 3.0b remains default; Japanese is selectable before launching.
  Both use your original game file, with separate saved backup data.
- Retains supplied Alpha 2 art; Saturn cover -> disc/description/language
  page -> launch; MAX before HYPER; unconnected Dreamcast matching disc.
- Precompiled D3D11 shaders and first-run progress/hardware checks retained.
  Hardware self-tests stay enabled. No software rendering fallback exists.

DIAGNOSTICS
F12 saves the displayed Windows BMP and a matching .agpu resource capture
under logs. New music-stream, mixer-readiness and audio-device queue records
help trace the reported Gen-stage delay on the actual affected route.
Developer reference PNGs are included under verification. They are labelled
and are not screenshots from a Windows GPU. They do not prove Windows FPS.

STILL OPEN
The reported delayed Gen music and special Arcade Akuma-entry corruption
have not been reproduced/resolved on that exact route. Ordinary Gen/Akuma
VS trials pass; routed music samples exist before/at battle in those trials.
Compact two-player selection, complete outcome/collection coverage and
measured Windows GPU performance/visual acceptance remain unfinished.
NAOMI is paused; the Dreamcast matching-service disc is not connected.

This player uses hardware D3D11 and the requested Mednafen 1.32.1 SH7095
interpreter CPU backend. It is not a completed static recompilation.
External replacement music policy: MP3, 44.1 kHz, 192 kbps, stereo.
Mednafen Team: GPL version 2 or later; licenses/Mednafen_COPYING.txt.
Pinned source and rebuild material are retained with the source checkpoints.
"""
binary=exe.read_bytes()
if b'Saturn-Mednafen-D3D-diagnostic-20' not in binary or b'Saturn GPU Update 15' not in binary:raise SystemExit('Wrong diagnostic revision in executable')
for name in ['vdp1','vdp2','presentation','restore_canvas']:
 if (ROOT/f'cache/saturn/shaders/{name}.cso').read_bytes() not in binary:raise SystemExit('Current verified shader absent from executable: '+name)
files={name:binary for name in ['AlphaSaturn.exe','AlphaSaturn_GPU_Test.exe','AlphaSaturn_GPU_Update15.exe']}
files.update({'READ_ME.txt':readme.encode(),'licenses/Mednafen_COPYING.txt':(ROOT/'third_party/mednafen-1.32.1/COPYING').read_bytes()})
collection=ROOT/'build/collection_windows/AlphaAnthology.exe'
if sha(collection.read_bytes())!=read('collection_windows_cache.json')['build']['sha256']:raise SystemExit('Verified collection binary changed')
files['AlphaAnthology.exe']=collection.read_bytes()
names=re.search(r'constexpr std::array names\{([^}]+)\}',(ROOT/'src/anthology_carousel.h').read_text())
if not names:raise SystemExit('Menu texture list changed')
menu_names=re.findall(r'"([^"]+)"',names.group(1))
if len(menu_names)!=31 or any(not (ROOT/'cache/menu'/(name+'.rgba')).is_file() for name in menu_names):raise SystemExit('Current complete menu assets required locally')
for name in ['alpha2-logo','saturn-zero3-disc','saturn-zero3-cover','upper-dreamcast-disc']:files['menu/'+name+'.rgba']=(ROOT/'cache/menu'/(name+'.rgba')).read_bytes()
files['menu/saturn-description.txt']=(ROOT/'cache/menu/saturn-description.txt').read_bytes()
for name in ['english-3.0b.apatch','ENGLISH_TRANSLATION_CREDITS.txt']:files['data/saturn/'+name]=(ROOT/'data/saturn'/name).read_bytes()
if sha(files['data/saturn/english-3.0b.apatch'])!=reports['saturn_translation_patch.json']['sha256']:raise SystemExit('Verified translation pack changed')
for ref in sorted((ROOT/'reference/review/update15').glob('*.png')):files['verification/'+ref.name]=ref.read_bytes()
manifest=dict(diagnostic_number=20,update_number=15,completed_collection_build=False,windows_hardware_execution_verified=False,windows_visual_confirmation_pending=True,cpu_backend='Mednafen 1.32.1 SH7095 interpreter',software_rasterizer=False,firmware_included=False,game_files_included=False,hyper_music_included=False,requires_existing='SDL3.dll and existing anthology installation/game files',checks={name:dict(passed=True,sha256=sha((ROOT/'evidence'/name).read_bytes())) for name in checks},files=[dict(path=name,bytes=len(data),sha256=sha(data)) for name,data in files.items()])
manifest['developer_reference_images']=[p for p in files if p.startswith('verification/')]
files['UPDATE_MANIFEST.json']=(json.dumps(manifest,indent=2)+'\n').encode()
output=ROOT.parent/'Saturn_Mednafen_GPU_Update_15.zip';pending=output.with_suffix('.partial.zip')
with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
 for name,data in files.items():z.writestr(name,data)
with zipfile.ZipFile(pending) as z:
 if z.testzip() or set(z.namelist())!=set(files) or any(z.read(name)!=data for name,data in files.items()):raise SystemExit('ZIP CRC/member/payload verification failed')
pending.replace(output);result=dict(path=str(output),bytes=output.stat().st_size,sha256=sha(output.read_bytes()),crc_and_payloads_verified=True,completed_build=False)
(ROOT/'evidence/saturn_gpu_diagnostic_package.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
