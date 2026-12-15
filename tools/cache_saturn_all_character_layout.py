#!/usr/bin/env python3
"""Keep the verified roster graphics compactly, without resumable CPU state."""
import hashlib
import io
import json
from pathlib import Path
import subprocess
import tarfile

ROOT=Path(__file__).resolve().parents[1]
WORK=ROOT/'build/saturn_all_character_layout'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    compact=WORK/'compact'
    includes=[Path('/tmp/alpha-saturn-reference/include'),ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include']
    subprocess.run(['cc','-std=gnu11','-O2',*['-I'+str(p) for p in includes],str(ROOT/'tools/compact_saturn_graphics.c'),'-o',str(compact)],check=True)
    cases=json.loads((WORK/'cases.json').read_text());rows=[]
    archive=ROOT/'cache/oracle/saturn/all_character_layout.tar.xz';pending=archive.with_suffix('.partial')
    temporary=WORK/'compact-current.render'
    with tarfile.open(pending,'w:xz',preset=3) as tar:
        def add(path,relative=None):
            relative=relative or str(path.relative_to(ROOT));row=dict(path=relative,bytes=path.stat().st_size,sha256=sha(path));rows.append(row);tar.add(path,arcname=relative,recursive=False)
        for case in cases:
            directory=WORK/case['name'].lower();add(directory/'inputs.txt')
            for field in [1400,1800,2200]:
                source=directory/f'field-{field}.render';subprocess.run([str(compact),str(source),str(temporary)],check=True,capture_output=True)
                add(temporary,str(source.relative_to(ROOT)));add(directory/f'field-{field}.v2');add(directory/f'field-{field}.ops.json')
        for path in [WORK/'cases.json',WORK/'binary-sources.json',ROOT/'evidence/saturn_all_character_layout.json']:
            add(path)
        for name in ['gpu_canvas.cpp','select_layout.h','story_layout.h','scene_layout.h']:add(ROOT/'build/saturn_layout_108'/name)
        manifest=dict(files=rows,roster_paths=33,graphics_captures=99,graphics_only=True,execution_save_states=False,
            original_cpu_and_audio_memory_removed=True,windows_gpu_execution=False)
        data=(json.dumps(manifest,indent=2)+'\n').encode();member=tarfile.TarInfo('ROSTER_GRAPHICS.json');member.size=len(data);tar.addfile(member,io.BytesIO(data))
    temporary.unlink()
    with tarfile.open(pending) as tar:
        for row in rows:
            data=tar.extractfile(row['path']).read();assert len(data)==row['bytes'] and hashlib.sha256(data).hexdigest()==row['sha256']
    pending.replace(archive)
    report=dict(path=str(archive.relative_to(ROOT)),bytes=archive.stat().st_size,sha256=sha(archive),
        roster_paths=33,graphics_captures=99,graphics_only=True,execution_save_states=False,all_payloads_verified=True,shipping=False)
    (ROOT/'reference/saturn_all_character_layout_fixtures.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
