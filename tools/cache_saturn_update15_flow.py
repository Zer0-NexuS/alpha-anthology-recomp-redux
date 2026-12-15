#!/usr/bin/env python3
"""Keep compact, non-resumable graphics and proof inputs for Update 15."""
import hashlib
import io
import json
from pathlib import Path
import subprocess
import tarfile

ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    flow=json.loads((ROOT/'evidence/saturn_update15_flow.json').read_text())
    scenes=json.loads((ROOT/'evidence/saturn_update15_scene_replays.json').read_text())
    assert flow['passed'] and scenes['passed']
    selected=set()
    def add(p):
        assert p.is_file(),str(p)
        selected.add(p)
    for base in scenes['current_intro_captures']+scenes['current_other_captures']:
        for ext in ('.render','.v2'):add(ROOT/(base+ext))
    for p in (ROOT/'build/saturn_intro_title/flash').glob('*'):
        if p.suffix in ('.render','.v2') or p.name=='check.log':add(p)
    for folder in ['build/saturn_intro_title/current-wide','build/saturn_intro_title/current-normal',
                   'build/saturn_intro_title/baseline-normal','build/saturn_update14_regression',
                   'build/saturn_update15_cold','build/saturn_hud_backing']:
        for p in (ROOT/folder).rglob('*'):
            if p.is_file() and (p.suffix in ('.json','.log','.txt') or p.name.endswith('.reference.ppm')):add(p)
    add(ROOT/'build/saturn_intro_title/check.log')
    for p in (ROOT/'build/saturn_all_character_layout').rglob('*'):
        if p.is_file() and '.corrected-' in p.name and p.suffix in ('.json','.ppm'):add(p)
    for row in json.loads((ROOT/'evidence/saturn_transition_layout.json').read_text())['cases']:
        for width in (384,512):
            for ext in ('ops.json','ppm'):add(ROOT/(row['capture']+f'.wide-{width}.{ext}'))
    for row in json.loads((ROOT/'evidence/saturn_versus_layout.json').read_text())['cases']:
        for width in (384,512):
            for ext in ('ops.json','ppm'):add(ROOT/(row['capture']+f'.versus-{width}.{ext}'))
    for base in [r['capture']for r in flow['outcome_quotes']]+[f'build/saturn_continue/field-{f}'for f in (8200,8300,8400,8500,8600,8800)]:
        for width in (384,512):add(ROOT/(base+f'.before-{width}.ppm'))
    work=ROOT/'build/saturn_update15_replays';temporary=work/'compact-current.render'
    compact=ROOT/'build/saturn_all_character_layout/compact'
    archive=ROOT/'cache/oracle/saturn/update15_flow.tar.xz';pending=archive.with_suffix('.partial');rows=[]
    with tarfile.open(pending,'w:xz',preset=3)as tar:
        for p in sorted(selected):
            name=str(p.relative_to(ROOT));source=p
            if p.suffix=='.render':
                subprocess.run([str(compact),str(p),str(temporary)],check=True,capture_output=True)
                source=temporary
            rows.append(dict(path=name,bytes=source.stat().st_size,sha256=sha(source)))
            tar.add(source,arcname=name,recursive=False)
        manifest=dict(files=rows,graphics_only=True,execution_save_states=False,shipping=False,
                      developer_hud_images_are_separate_reference_oracles=True)
        data=(json.dumps(manifest,indent=2)+'\n').encode();info=tarfile.TarInfo('UPDATE15_GRAPHICS.json');info.size=len(data);tar.addfile(info,io.BytesIO(data))
    temporary.unlink(missing_ok=True)
    with tarfile.open(pending)as tar:
        for row in rows:
            data=tar.extractfile(row['path']).read();assert len(data)==row['bytes']and hashlib.sha256(data).hexdigest()==row['sha256']
    pending.replace(archive)
    result=dict(path=str(archive.relative_to(ROOT)),bytes=archive.stat().st_size,sha256=sha(archive),
                files=len(rows),all_payloads_verified=True,graphics_only=True,execution_save_states=False,shipping=False)
    (ROOT/'reference/saturn_update15_flow_fixtures.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))
if __name__=='__main__':main()
