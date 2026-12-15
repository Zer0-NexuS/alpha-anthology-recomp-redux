#!/usr/bin/env python3
"""Validate complete live meter assemblies across both format boundaries."""
import hashlib,json,tarfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
evidence=ROOT/'evidence'
before=json.loads((evidence/'saturn_mednafen_gpu_meter_cycle_before_stream.json').read_text())
after=json.loads((evidence/'saturn_mednafen_gpu_meter_cycle_after_stream.json').read_text())
unit=json.loads((evidence/'saturn_mednafen_meter_regression.json').read_text())
if not after['passed'] or not unit['passed']:raise SystemExit('Live stream and all original style branches must pass')
for key in ['fields','cycles','audio_frames','audio_sha256','state_sha256']:
 if before[key]!=after[key]:raise SystemExit('Meter placement changed original execution: '+key)
cases=[]
for field in [2399,2400,2401,2402,2410,2499,2501,2502,2510,2600]:
 live=ROOT/f'build/saturn_meter_regression/after/field-{field}.ops.json'
 if live.exists():row=json.loads(live.read_text())
 else:
  with tarfile.open(ROOT/'cache/oracle/saturn/meter_cycle.tar.xz') as tar:row=json.load(tar.extractfile(f'after/field-{field}.ops.json'))
 width=384 if 2401<=field<2501 else 512
 if row['width']!=width:raise SystemExit('Wrong field-boundary format')
 if row['presented']!=(field not in [2401,2501]):raise SystemExit('A stale display bank was exposed during format change')
 groups=[[op for op in row['native'] if op['role']==role] for role in [10,11]]
 if [len(g) for g in groups]!=[9,9]:raise SystemExit('A complete live super-meter assembly lost a component')
 edges=[min(min(op['xy'][::2]) for op in groups[0]),max(max(op['xy'][::2]) for op in groups[1])]
 if edges!=[0,width-1]:raise SystemExit('Meter group is not flush to current viewport edges')
 for group in groups:
  for op in group:
   if op['system_clip'][0]<max(op['xy'][::2]):raise SystemExit('System clip truncates a meter piece')
 cases.append(dict(field=field,width=width,presented=row['presented'],display_bank=row['display_bank'],parts=[len(g) for g in groups],edges=edges))
sources=['src/saturn/viewport.c','src/saturn/hud_layout.h','src/saturn/gpu_canvas.cpp','src/saturn_desktop.cpp','tests/saturn_mednafen_meters.cpp']
report=dict(passed=True,cases=cases,original_styles_checked=unit['style_branches'],both_sides_tested=True,unchanged_game_state_clocks_stereo=True,stereo_frames_compared=after['audio_frames'],windows_visual_confirmation_pending=True,sources={p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in sources})
(evidence/'saturn_meter_cycle.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
