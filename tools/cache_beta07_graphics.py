#!/usr/bin/env python3
"""Preserve hashed developer graphics fixtures for recovery; no release media."""
import hashlib,io,json,subprocess,tarfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def write(name,files,compact=False):
    rows=[];dest=ROOT/'cache/oracle'/name;dest.parent.mkdir(parents=True,exist_ok=True);pending=dest.with_suffix('.partial')
    with tarfile.open(pending,'w:xz',preset=3)as tar:
        for p in files:
            path=p;row=dict(path=str(p.relative_to(ROOT)),bytes=p.stat().st_size,sha256=sha(p))
            if compact and p.suffix=='.render':
                path=ROOT/'build/saturn_native_scene/compact-current.render';subprocess.run([str(ROOT/'build/saturn_native_scene/compact'),str(p),str(path)],check=True);row.update(original_sha256=row['sha256'],bytes=path.stat().st_size,sha256=sha(path))
            tar.add(path,arcname=row['path'],recursive=False);rows.append(row)
        meta=dict(files=rows,shipping=False,graphics_only=True,execution_save_states=False);data=(json.dumps(meta,indent=2)+'\n').encode();m=tarfile.TarInfo('GRAPHICS_MANIFEST.json');m.size=len(data);tar.addfile(m,io.BytesIO(data))
    with tarfile.open(pending)as tar:
        for r in rows:
            data=tar.extractfile(r['path']).read();assert len(data)==r['bytes']and hashlib.sha256(data).hexdigest()==r['sha256']
    pending.replace(dest);return dict(path=str(dest.relative_to(ROOT)),bytes=dest.stat().st_size,sha256=sha(dest),files=len(rows),all_payloads_verified=True,shipping=False,graphics_only=True,execution_save_states=False)
def main():
    base=ROOT/'build/saturn_attract_patch07';files=sorted(p for p in base.rglob('field-*')if p.is_file()and p.suffix in ['.render','.v2','.json','.ppm'])
    result={'saturn':write('saturn/patch07_attract.tar.xz',files,True)}
    files=[]
    for frame in [1800,2100,2700,3300,3500]:
        files.extend(ROOT/f'build/naomi_recovery/native_services_frames/input-{frame}.{ext}'for ext in ['ta','vram','regs'])
        files.extend(ROOT/f'build/naomi_recovery/{kind}-{frame}.rgba'for kind in ['original','compute'])
        files.extend(ROOT/f'build/naomi_recovery/packet-{frame}.{ext}'for ext in ['commands','tiles'])
        files.append(ROOT/f'build/naomi_session_replay/final/frame-{frame}.rgba')
    result['naomi']=write('naomi/patch07_native_gpu.tar.xz',files)
    (ROOT/'evidence/beta07_graphics_fixture_cache.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
