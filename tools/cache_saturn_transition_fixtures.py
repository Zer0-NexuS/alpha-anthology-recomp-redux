#!/usr/bin/env python3
"""Keep compact graphics-only inputs for the exact transition audit."""
from pathlib import Path
import hashlib,io,json,shutil,subprocess,tarfile
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
work=ROOT/'build/saturn_transition_fixture_cache';work.mkdir(exist_ok=True)
inc=[Path('/tmp/alpha-saturn-reference/include'),ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include'];compact=work/'compact'
subprocess.run(['cc','-std=gnu11','-O2',*['-I'+str(p) for p in inc],str(ROOT/'tools/compact_saturn_graphics.c'),'-o',str(compact)],check=True)
captures=[ROOT/r['capture'] for r in json.loads((ROOT/'evidence/saturn_transition_layout.json').read_text())['cases']]
captures += [ROOT/p for p in ['build/saturn_transition/field-1800','build/saturn_transition/field-1900','build/saturn_transition/japanese/field-1800','build/saturn_transition/field-2120','build/saturn_ready/field-2360','build/saturn_ready/japanese/field-2360','build/saturn_match_flow/field-7000']]
rows=[];comparisons=0
for p in captures:
 destination=work/p.relative_to(ROOT);destination.parent.mkdir(parents=True,exist_ok=True)
 for suffix in ['.render','.v2']:
  original=Path(str(p)+suffix);copy=Path(str(destination)+suffix)
  if suffix=='.render':subprocess.run([str(compact),str(original),str(copy)],check=True,capture_output=True)
  else:shutil.copyfile(original,copy)
  rows.append(dict(path=str(original.relative_to(ROOT)),bytes=copy.stat().st_size,sha256=sha(copy),original_source_sha256=sha(original)))
 subprocess.run([str(ROOT/'build/saturn_native_scene/replay'),'.compact-proof',str(p),str(destination)],check=True,capture_output=True)
 for width in [384,512]:
  for ext in ['ppm','ops.json']:
   assert sha(Path(str(p)+f'.compact-proof-{width}.{ext}'))==sha(Path(str(destination)+f'.compact-proof-{width}.{ext}'));comparisons+=1
for relative in ['build/saturn_native_scene/gpu_canvas_checkpoint107.cpp','build/saturn_native_scene/gpu_canvas_before_transitions.cpp']:
 p=ROOT/relative;copy=work/relative;copy.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(p,copy);rows.append(dict(path=relative,bytes=copy.stat().st_size,sha256=sha(copy)))
archive=ROOT/'cache/oracle/saturn/versus_round_transitions.tar.xz';pending=archive.with_suffix('.partial')
manifest=dict(files=rows,graphics_only=True,shipping=False,graphics_sanitized=True,execution_save_states=False,captures=len(captures),replay_comparisons=comparisons,player_source_sha256=sha(ROOT/'src/saturn/gpu_canvas.cpp'))
with tarfile.open(pending,'w:xz',preset=3) as t:
 data=(json.dumps(manifest,indent=2)+'\n').encode();m=tarfile.TarInfo('LAYOUT_FIXTURES.json');m.size=len(data);t.addfile(m,io.BytesIO(data))
 for row in rows:t.add(work/row['path'],arcname=row['path'],recursive=False)
with tarfile.open(pending) as t:
 for row in rows:
  data=t.extractfile(row['path']).read();assert len(data)==row['bytes'] and hashlib.sha256(data).hexdigest()==row['sha256']
pending.replace(archive);report={k:v for k,v in manifest.items() if k!='files'};report.update(path=str(archive.relative_to(ROOT)),bytes=archive.stat().st_size,sha256=sha(archive),all_payloads_verified=True)
(ROOT/'reference/saturn_transition_fixtures.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
