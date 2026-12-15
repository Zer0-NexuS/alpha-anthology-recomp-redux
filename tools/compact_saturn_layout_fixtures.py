#!/usr/bin/env python3
"""Strip duplicate CPU/audio data after checking all retained graphics replays."""
from pathlib import Path
import hashlib,io,json,shutil,subprocess,tarfile
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 archive=ROOT/'cache/oracle/saturn/select_story_layout.tar.xz';work=ROOT/'build/saturn_compact_layout';work.mkdir(exist_ok=True)
 with tarfile.open(archive) as t:prior=json.load(t.extractfile('LAYOUT_FIXTURES.json'))
 inc=[Path('/tmp/alpha-saturn-reference/include'),ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include'];exe=work/'compact'
 subprocess.run(['cc','-std=gnu11','-O2',*['-I'+str(p) for p in inc],str(ROOT/'tools/compact_saturn_graphics.c'),'-o',str(exe)],check=True)
 roots=[];rows=[]
 for row in prior['files']:
  source=ROOT/row['path'];dest=work/row['path'];dest.parent.mkdir(parents=True,exist_ok=True)
  if source.suffix=='.render':subprocess.run([str(exe),str(source),str(dest)],check=True);roots.append((source.with_suffix(''),dest.with_suffix('')))
  else:shutil.copyfile(source,dest)
  rows.append(dict(path=row['path'],bytes=dest.stat().st_size,sha256=sha(dest),original_source_sha256=row.get('original_source_sha256',sha(source))))
 replay=ROOT/'build/saturn_native_scene/replay'
 subprocess.run([str(replay),'.compact-check',*[str(p) for pair in roots for p in pair]],check=True,capture_output=True)
 comparisons=0
 for original,compact in roots:
  for width in [384,512]:
   for ext in ['ppm','ops.json']:
    assert sha(Path(str(original)+f'.compact-check-{width}.{ext}'))==sha(Path(str(compact)+f'.compact-check-{width}.{ext}'));comparisons+=1
 manifest=dict(prior,files=rows,graphics_sanitized=True,execution_save_states=False,duplicate_cpu_audio_and_framebuffer_data_removed=True,reference_comparisons=comparisons)
 pending=archive.with_suffix('.partial')
 with tarfile.open(pending,'w:xz',preset=3) as t:
  data=(json.dumps(manifest,indent=2)+'\n').encode();m=tarfile.TarInfo('LAYOUT_FIXTURES.json');m.size=len(data);t.addfile(m,io.BytesIO(data))
  for row in rows:t.add(work/row['path'],arcname=row['path'],recursive=False)
 with tarfile.open(pending) as t:
  for row in rows:
   data=t.extractfile(row['path']).read();assert len(data)==row['bytes'] and hashlib.sha256(data).hexdigest()==row['sha256']
 old=archive.stat().st_size;pending.replace(archive)
 report=dict(path=str(archive.relative_to(ROOT)),bytes=archive.stat().st_size,sha256=sha(archive),files=len(rows),all_payloads_verified=True,graphics_only=True,graphics_sanitized=True,shipping=False,previous_bytes=old,replay_comparisons=comparisons,all_reference_pixels_and_commands_identical=True)
 (ROOT/'reference/saturn_layout_fixtures.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
