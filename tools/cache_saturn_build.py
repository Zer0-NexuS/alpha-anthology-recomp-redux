#!/usr/bin/env python3
"""Preserve verified Linux AOT objects across workspace resets, never ship them."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tarfile
import io

ROOT=Path(__file__).resolve().parents[1]
FOLDERS={name:Path('/tmp/alpha-saturn-'+name) for name in ['native','sound','reference']}
BUILDERS=['tools/build_saturn_native.py','tools/build_saturn_sound.py','tools/build_saturn_reference.py']

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def compiler():
    cc=Path(subprocess.check_output(['sh','-c','command -v cc'],text=True).strip()).resolve()
    return dict(driver_sha256=sha(cc),version=subprocess.check_output(['cc','--version'],text=True),
        target=subprocess.check_output(['cc','-dumpmachine'],text=True).strip())

def fingerprint(kind,source,root):
    ref=root/'third_party/SaturnRecomp';private=FOLDERS['reference']
    if kind=='native':
        generated=FOLDERS[kind]/'generated'
        flags=['cc','-std=gnu11','-O2','-ffunction-sections','-fdata-sections',*['-I'+str(p) for p in
            [generated,private/'include',root/'src/saturn',ref/'runner/include',ref/'external/sh2-recomp-core/common']]]
        identity=sha(generated/'semantics.h')+sha(private/'include/saturn.h')+sha(ROOT/'src/saturn/sh2_native_registry.h')
        value=hashlib.sha256((sha(source)+identity+str(flags)).encode()).hexdigest()
        if source.name=='native_core.c':value=hashlib.sha256((value+sha(ROOT/'src/saturn/idle_wait.inc')+sha(ROOT/'src/saturn/main_idle_wait.inc')+sha(ROOT/'src/saturn/native_boot.h')).encode()).hexdigest()
        return value
    if kind=='sound':
        generated=FOLDERS[kind]/'generated'
        flags=['cc','-std=gnu11','-O2','-ffunction-sections','-fdata-sections',
            '-I'+str(generated),'-I'+str(ref/'runner/include'),'-I'+str(root/'src/saturn')]
        identity=sha(generated/'semantics.h')+sha(ROOT/'src/saturn/m68k_native_registry.h')+str(flags)
        return hashlib.sha256((sha(source)+identity).encode()).hexdigest()
    flags=['cc','-std=gnu11','-O2','-D_FILE_OFFSET_BITS=64',*['-I'+str(p) for p in
        [private/'include',root/'tools',root/'src/saturn',ref/'runner/include',ref/'recompiler/include',
         ref/'external/sh2-recomp-core/common',root/'third_party/libchdr/include']]]
    value=hashlib.sha256((sha(source)+sha(private/'include/disc.h')+sha(private/'include/saturn.h')+
        sha(ROOT/'tools/saturn_code_observer.h')+str(flags)).encode()).hexdigest()
    if source.name=='m68k.c':value=hashlib.sha256((value+sha(ROOT/'tools/saturn_sound_observer.h')).encode()).hexdigest()
    if source==ROOT/'src/saturn/viewport.c':value=hashlib.sha256((value+sha(ROOT/'src/saturn/viewport.h')+sha(ROOT/'src/saturn/hud_layout.h')+sha(ROOT/'src/saturn/viewport_sites.inc')+sha(ROOT/'src/saturn/player_bounds.inc')+sha(ROOT/'src/saturn/meter_layout.inc')).encode()).hexdigest()
    if source==ROOT/'src/saturn/loading.c' or source==private/'cdblock.c':value=hashlib.sha256((value+sha(ROOT/'src/saturn/loading.h')+sha(ROOT/'src/saturn/loading_policy.inc')+sha(ROOT/'src/saturn/scene_policy.inc')).encode()).hexdigest()
    if source.name in ['native_boot.c','native_save.c']:value=hashlib.sha256((value+sha(ROOT/'src/saturn/native_boot.h')+sha(ROOT/'src/saturn/native_save.h')).encode()).hexdigest()
    return value

def sources(kind):
    folder=FOLDERS[kind]
    if kind!='reference':
        yield from [folder/('native_core.c' if kind=='native' else 'native_sound_core.c'),*sorted((folder/'generated').glob('*.c'))]
    else:
        yield from folder.glob('*.c')
        for path in [*sorted((ROOT/'third_party/SaturnRecomp/runner/src').glob('*.c')),
            *sorted((ROOT/'third_party/SaturnRecomp/recompiler/src').glob('*.c')),
            ROOT/'third_party/SaturnRecomp/external/sh2-recomp-core/common/sh2_decoder.c',
            *sorted((ROOT/'src/saturn').glob('*.c'))]:
            if not (folder/path.name).exists():yield path

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('action',choices=['save','restore'])
    p.add_argument('--archive',type=Path,default=ROOT/'cache/build/saturn_linux_aot.tar.xz')
    p.add_argument('--components',nargs='+',choices=list(FOLDERS),default=list(FOLDERS),help='Restore only components whose own builder is unchanged')
    a=p.parse_args()
    if a.action=='save':
        rows=[]
        for kind,folder in FOLDERS.items():
            for path in sorted(folder.rglob('*')):
                if path.is_file() and path.suffix in ['.c','.h','.o','.sha256']:
                    rows.append(dict(kind=kind,path=path.relative_to(folder).as_posix(),sha256=sha(path),bytes=path.stat().st_size))
        manifest=dict(compiler=compiler(),root=str(ROOT),files=rows,builders={path:sha(ROOT/path) for path in BUILDERS},shipping=False)
        a.archive.parent.mkdir(parents=True,exist_ok=True);pending=a.archive.with_suffix('.partial')
        with tarfile.open(pending,'w:xz' if a.archive.suffix=='.xz' else 'w:gz',**({'preset':3} if a.archive.suffix=='.xz' else {'compresslevel':6})) as tar:
            data=(json.dumps(manifest,indent=2)+'\n').encode();info=tarfile.TarInfo('BUILD_CACHE.json');info.size=len(data);tar.addfile(info,io.BytesIO(data))
            for row in rows:tar.add(FOLDERS[row['kind']]/row['path'],arcname=row['kind']+'/'+row['path'],recursive=False)
        pending.replace(a.archive)
        print(json.dumps(dict(archive=str(a.archive),bytes=a.archive.stat().st_size,sha256=sha(a.archive),files=len(rows))))
        return
    with tarfile.open(a.archive,'r:*') as tar:
        manifest=json.load(tar.extractfile('BUILD_CACHE.json'))
        if manifest['compiler']!=compiler():raise SystemExit('Compiler/target changed; rebuild instead of restoring objects')
        builders=dict(zip(FOLDERS,BUILDERS))
        if any(manifest['builders'][builders[k]]!=sha(ROOT/builders[k]) for k in a.components):raise SystemExit('Selected component build script changed; rebuild its objects')
        expected={'BUILD_CACHE.json',*(row['kind']+'/'+row['path'] for row in manifest['files'])}
        if len(tar.getmembers())!=len(expected) or set(tar.getnames())!=expected:raise SystemExit('Unexpected build cache members')
        for row in manifest['files']:
            if row['kind'] not in a.components:continue
            relative=Path(row['path'])
            if relative.is_absolute() or '..' in relative.parts or row['kind'] not in FOLDERS:raise SystemExit('Unsafe build cache member')
            member=tar.getmember(row['kind']+'/'+row['path'])
            if not member.isfile():raise SystemExit('Non-file build cache member')
            data=tar.extractfile(member).read()
            if len(data)!=row['bytes'] or hashlib.sha256(data).hexdigest()!=row['sha256']:raise SystemExit('Build cache checksum mismatch')
            target=FOLDERS[row['kind']]/relative;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
    rebased=0
    for kind in a.components:
        for source in sources(kind):
            obj=(FOLDERS[kind] if kind=='reference' else FOLDERS[kind]/'objects')/(source.stem+'.o');stamp=obj.with_suffix('.sha256')
            if obj.exists() and stamp.exists() and stamp.read_text()==fingerprint(kind,source,Path(manifest['root'])):
                stamp.write_text(fingerprint(kind,source,ROOT));rebased+=1
    print(json.dumps(dict(restored=True,compiler_identity_verified=True,files=len(manifest['files']),rebased_object_stamps=rebased)))

if __name__=='__main__':main()
