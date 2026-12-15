#!/usr/bin/env python3
"""Compare real two-player V-ISM captures before/after complete cap placement."""
import json,hashlib,tarfile
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1];work=ROOT/'build/saturn_meter_regression';cases=[]
before=json.loads(next(l for l in (work/'v-images-before.out').read_text().splitlines() if l.startswith('{')))
after=json.loads((ROOT/'evidence/saturn_mednafen_software_v_images_after_stream.json').read_text())
for key in ['fields','cycles','state_sha256','audio_frames','audio_sha256']:
 if before[key]!=after[key]:raise SystemExit('V-ISM cap placement changed original execution: '+key)
for field in [2399,2402,2450,2502,2510]:
 a=Image.open(work/f'v-reference-before/field-{field}.reference.ppm').convert('RGB');b=Image.open(work/f'v-reference-after/field-{field}.reference.ppm').convert('RGB');w,h=a.size
 if b.size!=a.size:raise SystemExit('Capture geometry changed')
 ranges=[(172,188),(196,212),(180,204)] if w==384 else [(172,188),(324,340),(244,268)]
 changed=[(x,y) for y in range(h) for x in range(w) if a.getpixel((x,y))!=b.getpixel((x,y))]
 if not changed or any(not(204<=y<220 and any(lo<=x<hi for lo,hi in ranges)) for x,y in changed):raise SystemExit('A pixel outside the proven old/new cap footprints changed')
 for lo,hi in ranges[:2]:
  if not any(lo<=x<hi for x,y in changed):raise SystemExit('Missing visual correction on one player')
 ops=json.loads((work/f'v-cap-after/field-{field}.ops.json').read_text());groups=[[o for o in ops['native'] if o['role']==r] for r in [10,11]]
 if not all(groups) or min(min(o['xy'][::2]) for o in groups[0])!=0 or max(max(o['xy'][::2]) for o in groups[1])!=w-1:raise SystemExit('Whole V-ISM assemblies are not flush')
 for op in ops['native']:
  if op['kind']==1 and min(op['xy'][1::2])>=196 and op['colr'] in [0x1b0,0x1c0,0xfe0,0xfe4] and op['role'] not in [10,11]:raise SystemExit('Actual V-ISM match has an unclassified meter piece')
 cases.append(dict(field=field,width=w,changed_pixels=len(changed),pixels_outside_cap_footprints_changed=0,parts=[len(g) for g in groups]))
report=dict(passed=True,cases=cases,both_players_v_ism=True,original_menu_and_activation_inputs=True,game_state_clocks_stereo_unchanged=True,stereo_frames=after['audio_frames'],windows_gpu_execution=False,windows_confirmation_pending=True,sources={p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in ['src/saturn/meter_layout.inc','src/saturn/viewport.c','src/saturn/gpu_canvas.cpp','tests/saturn_hud/cold-versus-both-v.seq']})
(ROOT/'evidence/saturn_v_ism_caps.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
archive=ROOT/'cache/oracle/saturn/v_ism_visual.tar.xz'
with tarfile.open(archive,'w:xz',preset=3) as tar:
 for version in ['before','after']:
  for field in [2399,2402,2450,2502,2510]:tar.add(work/f'v-reference-{version}/field-{field}.reference.ppm',arcname=f'{version}/field-{field}.ppm',recursive=False)
 for path in sorted((work/'v-cap-after').glob('*.ops.json')):tar.add(path,arcname='commands/'+path.name,recursive=False)
