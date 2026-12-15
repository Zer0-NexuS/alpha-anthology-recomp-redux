#!/usr/bin/env python3
"""Revalidate retained intro/meter proofs against fresh current command runs."""
from pathlib import Path
import hashlib,json
ROOT=Path(__file__).resolve().parents[1]
def read(p):return json.loads((ROOT/p).read_text())
def log(p):return next(json.loads(l) for l in reversed((ROOT/p).read_text().splitlines()) if l.startswith('{'))
keys=['fields','cycles','audio_frames','audio_sha256','state_sha256']
cases=[]
for current,baseline in [('evidence/saturn_mednafen_gpu_update14_meter_cycle_stream.json','evidence/saturn_mednafen_gpu_meter_cycle_after_stream.json'),('build/saturn_update14_regression/v-caps/check.log','evidence/saturn_mednafen_gpu_intro_authentic_v_caps_stream.json'),('build/saturn_update14_regression/intro/check.log','evidence/saturn_mednafen_gpu_neutral_english_full_intro_stream.json')]:
 a=log(current) if current.endswith('.log') else read(current);b=read(baseline)
 assert a['passed'] and b['passed'];assert all(a[k]==b[k] for k in keys)
 cases.append(dict(current=current,baseline=baseline,fields=a['fields'],state_clocks_stereo_identical=True))
commands=[]
for folder,previous,fields in [('meters','build/saturn_meter_regression/after',[2399,2400,2401,2402,2410,2499,2501,2502,2510,2600]),('v-caps','build/saturn_meter_regression/v-cap-after',[2399,2402,2450,2502,2510]),('intro','build/saturn_translation/english-neutral',[2000])]:
 for field in fields:
  a=read(f'build/saturn_update14_regression/{folder}/field-{field}.ops.json');b=read(f'{previous}/field-{field}.ops.json')
  assert a==b,(folder,field)
  commands.append(dict(scope=folder,field=field,all_native_commands_and_display_metadata_identical=True))
layout=read('build/saturn_update14_regression/intro/layout.json')
assert layout['scene_transitions']==[dict(field=1,raster_intro=True),dict(field=2066,raster_intro=False)]
assert layout['intro_presentations']==1889
# The real GPU output path is unchanged; its original hardware tests remain
# required at startup. This static routing check does not claim GPU execution.
desktop=(ROOT/'src/saturn_desktop.cpp').read_text();canvas=(ROOT/'src/saturn/gpu_canvas.cpp').read_text()
assert 'if(presentation_.rasterIntro()){mode=alpha::DisplayMode::Authentic;effectiveWidth=384;}' in desktop
assert 'auto v=alpha::VideoViewport(w,h,effectiveWidth,frameHeight_,mode);' in desktop
assert 'f.params[790]=f.params[791]=0;' in canvas
assert read('evidence/saturn_mednafen_meter_regression.json')['checks']==60020
compatibility={
 'saturn_intro_authentic.json':['src/saturn/gpu_canvas.cpp','src/saturn_desktop.cpp','tests/saturn_gpu_stream.cpp'],
 'saturn_meter_cycle.json':['src/saturn/gpu_canvas.cpp','src/saturn_desktop.cpp'],
 'saturn_v_ism_caps.json':['src/saturn/gpu_canvas.cpp']}
# These older pixel proofs retain their original source fingerprints. Only
# the listed changes are covered by this fresh, exact command regression.
report=dict(passed=True,cold_execution_cases=cases,exact_command_cases=commands,intro_original_4_3_routing=True,intro_ends_at_field=2066,current_constructor_checks=60020,retained_pixel_proofs_compatible=compatibility,retained_pixel_proof_sha256={n:hashlib.sha256((ROOT/'evidence'/n).read_bytes()).hexdigest() for n in compatibility},windows_gpu_execution=False,sources={p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in ['src/saturn/gpu_canvas.cpp','src/saturn_desktop.cpp','tests/saturn_gpu_stream.cpp','src/saturn/select_layout.h','src/saturn/story_layout.h','src/saturn/versus_layout.h','src/saturn/round_layout.h','src/saturn/transition_layout.h','tools/check_saturn_update14_regressions.py']})
(ROOT/'evidence/saturn_update14_regressions.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
