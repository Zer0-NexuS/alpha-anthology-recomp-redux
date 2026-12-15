#!/usr/bin/env python3
"""Preserve Patch15 warm caches above immutable Source121 anchors."""
import argparse,hashlib,json,tarfile
from pathlib import Path
from cache_naomi121_build import ROOT,sha,write_cache

def main():
    p=argparse.ArgumentParser();p.add_argument('action',choices=['save','restore']);a=p.parse_args()
    record=ROOT/'reference/native122_build_cache.json'
    if a.action=='restore':
        for row in json.loads(record.read_text())['archives']:
            archive=ROOT/row['path'];assert sha(archive)==row['sha256']
            with tarfile.open(archive)as t:
                meta=json.load(t.extractfile('BUILD_CACHE.json'))
                for anchor in meta.get('anchors',[]):assert sha(ROOT/anchor['path'])==anchor['sha256']
                for r in meta['files']:
                    rel=Path(r['path']);assert not rel.is_absolute()and'..'not in rel.parts
                    b=t.extractfile(r['path']).read();assert len(b)==r['bytes']and hashlib.sha256(b).hexdigest()==r['sha256']
                    target=ROOT/rel;target.parent.mkdir(parents=True,exist_ok=True)
                    if target.is_symlink():target.unlink()
                    target.write_bytes(b);target.chmod(r['mode'])
            print('Verified cache restored:',row['path'],row['files'],flush=True)
        return
    anchors=[];baseline={}
    for name in ['collection_windows_aot.tar.xz','menu118_windows.tar.xz','dreamcast_windows_aot.tar.xz','regression119_windows.tar.xz','native120_windows.tar.xz','native121_windows.tar.xz','naomi121_private_profile.tar.xz']:
        f=ROOT/'cache/build'/name;anchors.append(dict(path=f.relative_to(ROOT).as_posix(),sha256=sha(f)))
        with tarfile.open(f)as t:
            for r in json.load(t.extractfile('BUILD_CACHE.json'))['files']:
                key=('build/collection_windows/'if name=='collection_windows_aot.tar.xz'else'')+r['path'];baseline[key]=r['sha256']
    def changed(files):
        return sorted({f for f in files if f.is_file()and baseline.get(f.relative_to(ROOT).as_posix())!=sha(f)})
    files=[]
    for folder in ['collection_windows','publicity_windows','naomi_windows','dreamcast_windows','dreamcast_windows/ending_objects','max_windows']:
        files.extend(f for f in(ROOT/'build'/folder).rglob('*')if f.is_file()and f.suffix in {'.o','.d','.sha256','.json','.exe','.a'})
    windows=write_cache('native122_windows.tar.xz',changed(files),dict(anchors=anchors,platform='Windows x64; exact checked Patch15 binaries'),checkpoint=122)
    print('Windows cache verified',windows['bytes'],flush=True)
    replay=json.loads((ROOT/'build/dreamcast_session_replay/build.json').read_text())
    files=[ROOT/r['path']for r in replay['objects']]
    for folder in ['build/dreamcast_session_replay/objects','build/naomi_native_services/objects','build/naomi_native_services/translator_objects','build/naomi_perf/objects']:
        files.extend(f for f in(ROOT/folder).glob('*')if f.suffix in {'.o','.json'})
    files.extend(ROOT/p for p in ['build/dreamcast_session_replay/build.json','build/dreamcast_session_replay/session-replay','build/naomi_native_services/dream-translate','build/naomi15/session-profile','build/tools/libalpha_chd.so','build/dreamcast15/shaders/draw.spv','build/dreamcast15/shaders/encode.spv'])
    private=write_cache('native122_private.tar.xz',changed(files),dict(anchors=anchors,platform='Private native diagnostics and original translator; never a release player',windows_performance_evidence=False),checkpoint=122)
    print('Private native cache verified',private['bytes'],flush=True)
    files=[]
    for name in ['final-review','review-japanese']:
        files.extend(f for f in(ROOT/'build/dreamcast15'/name).glob('*')if f.suffix in {'.bin','.rgba'}and not f.name.startswith('ram-'))
    captures=write_cache('dreamcast122_review.tar.xz',files,dict(scope='Exact raw captured VRAM/registers/commands/RGBA; sparse menu review only',windows_performance_evidence=False),checkpoint=122)
    result=dict(source_checkpoint=122,shipping=False,archives=[windows,private,captures]);record.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
