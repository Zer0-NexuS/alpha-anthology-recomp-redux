#!/usr/bin/env python3
"""Build a changed-file Windows update over a retained PA009 manifest.

The installed original HYPER ADX music is always reused. Runtime/user saves are
never collected. The baseline manifest is retained so repair/update generation
does not require another full copy of the music or the original ZIP payloads.
"""
from pathlib import Path
import argparse
import copy
import hashlib
import json
import struct
import zipfile

ROOT=Path(__file__).resolve().parents[1]


def sha(path):
    with path.open('rb') as file:return hashlib.file_digest(file,'sha256').hexdigest()


def windows_x64(path):
    with path.open('rb') as file:
        head=file.read(64)
        if len(head)!=64 or head[:2]!=b'MZ':raise ValueError('Expected Windows executable')
        file.seek(struct.unpack_from('<I',head,60)[0])
        if file.read(6)!=b'PE\0\0d\x86':raise ValueError('Expected Windows x64 executable')


def hyper_music(name):
    path=Path(name.lower())
    if path.parts[:2]!=('data','hyper'):return False
    if path.suffix in {'.adx','.aop','.azs','.mp3','.opus','.ogg','.wav','.flac','.raw'}:return True
    return path.parts[:3]==('data','hyper','audio') and path.suffix not in {'.json','.dll','.txt','.md'}


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--base',type=Path,required=True,help='Original PA009 core ZIP, or its retained BUILD_MANIFEST JSON')
    ap.add_argument('--exe',type=Path,required=True)
    ap.add_argument('--max-exe',type=Path,required=True)
    ap.add_argument('--runtime',type=Path,required=True)
    ap.add_argument('--output',type=Path,required=True)
    ap.add_argument('--source-checkpoint',type=int,required=True)
    ap.add_argument('--number',type=int,required=True)
    ap.add_argument('--notes',type=Path,help='Validated changes and limits for this numbered update')
    ap.add_argument('--saturn-exe',type=Path)
    ap.add_argument('--saturn-game',type=Path)
    args=ap.parse_args()
    windows_x64(args.exe);windows_x64(args.max_exe)
    if args.base.suffix.lower()=='.zip':
        with zipfile.ZipFile(args.base) as archive:base=json.loads(archive.read('BUILD_MANIFEST.json'))
    else:base=json.loads(args.base.read_text())
    if base['build']!='PA009' or base['revision']!=3:raise ValueError('This cumulative update requires the PA009 revision 3 base')
    base_update=int(base.get('update_number',0))
    if args.number<=base_update:raise ValueError('Update number must advance the installed baseline')
    base_label='PA009 revision 3'+(f' + update {base_update}' if base_update else '')
    cumulative=base_update==0
    baseline={r['path']:r for r in base['files']}
    if len(baseline)!=len(base['files']):raise ValueError('Duplicate baseline file')
    legacy_audio={r['path']:r for r in base.get('legacy_audio_files',[])}
    original_music={name:r for name,r in (baseline|legacy_audio).items() if name.lower().endswith('.adx')}
    if len(original_music)!=559:raise ValueError('Incomplete original music baseline')
    required_original_music={n:r for n,r in original_music.items() if n in baseline}
    candidates={'AlphaAnthology.exe':args.exe,'AlphaMax.exe':args.max_exe,
        'SDL3.dll':ROOT/'third_party/RecompHostKit/vendor/windows/bin/SDL3.dll',
        'data/filters/Normal2x.filt':ROOT/'third_party/RecompHostKit/assets/Normal2x.filt'}
    if args.saturn_exe:
        windows_x64(args.saturn_exe)
        candidates['AlphaSaturn.exe']=args.saturn_exe
        if args.saturn_game:candidates['data/saturn/game.chd']=args.saturn_game
    for path in sorted(args.runtime.rglob('*')):
        if not path.is_file():continue
        rel=path.relative_to(args.runtime)
        if rel.parts[:3]==('max','files','ms') or path.suffix.lower()=='.adx':continue
        name='data/'+rel.as_posix()
        if name=='data/saturn/bios.bin':continue
        if name in legacy_audio or hyper_music(name):continue
        candidates[name]=path
    # Cached source artwork remains outside the installed runtime. Deliver only
    # actual runtime files and binaries whose bytes differ from the fixed base.
    changes=[];target=dict(baseline)
    for name,path in sorted(candidates.items()):
        record={'path':name,'bytes':path.stat().st_size,'sha256':sha(path)};target[name]=record
        if baseline.get(name)!=record:changes.append((path,record))
    if not changes:raise ValueError('No changed files to deliver')
    if any(record['path'].lower().endswith('.adx') for _,record in changes):raise ValueError('An original music file entered the update')
    if any(hyper_music(record['path']) for _,record in changes):raise ValueError('A HYPER music payload entered the update')
    retained_hyper_music={n:r for n,r in baseline.items() if hyper_music(n)}
    target_manifest=copy.deepcopy(base)
    target_manifest.update(update_number=args.number,source_checkpoint=args.source_checkpoint,
        base_build=base_label,base_update_number=base_update,cumulative_update=cumulative,files=[target[n] for n in sorted(target)])
    patch={'base_build':base_label,'base_update_number':base_update,'update_number':args.number,'source_checkpoint':args.source_checkpoint,
        'cumulative':cumulative,'original_music_files_included':0,'reused_original_music_files':len(required_original_music),
        'windows_runtime_verified':False,'files':[dict(record,previous_sha256=baseline.get(record['path'],{}).get('sha256')) for _,record in changes],
        'installation':'Extract into the existing PA009 folder and replace files. Keep the existing data and music folders.'}
    notes=args.notes.read_text(encoding='utf-8').strip() if args.notes else 'See the accompanying update manifest for the exact changed files.'
    readme=f'''ALPHA ANTHOLOGY — PA009 UPDATE {args.number}

Requires the complete installed {base_label}.
Extract this update into that SAME folder and replace files when asked.
Run Start_Alpha_Anthology.cmd. Keep the existing data and music folders.

This is a changed-file update over {base_label}.
It includes {len(changes)} changed files and NO original HYPER music files.
The complete installed audio is reused. User saves/settings are untouched.
The full collection and Windows runtime/content acceptance remain unfinished.

CURRENT CONNECTIONS
Nine native game components: Alpha, Alpha 2, Zero 2 Alpha, Alpha 2 Gold,
Alpha 3, Upper (PS2), HYPER, Alpha 3 MAX and Gem Fighter.
Portable controller-only RetroArch: GBC Alpha, GBA Alpha 3 and SNES Alpha 2.
RetroArch menus are disabled. Start + Back/Select returns to the collection.
GBA/GBC use LCD3x and integer pixels. SNES uses Normal2x and authentic 4:3.
VSync and one-frame run-ahead are configured for all three portable games.
Saturn Zero 3 is available from its own carousel card when included in this update.

CHANGES AND VALIDATION
{notes}

The collection log identifies its executable revision. Retain
logs/AlphaAnthology.log and AlphaAnthology-previous.log when reporting a fault.
Protected installations fall back to the temporary AlphaAnthology-logs folder.
NAOMI Upper remains unlinked. Full collection content, all-scene widescreen,
measured Windows performance, startup, disc animations and online acceptance
remain unfinished. MAX is unchanged unless explicitly listed in the manifest.
'''
    args.output.parent.mkdir(parents=True,exist_ok=True);partial=args.output.with_suffix('.partial.zip')
    with zipfile.ZipFile(partial,'w',zipfile.ZIP_DEFLATED,compresslevel=6,allowZip64=True) as archive:
        for path,record in changes:
            data=path.read_bytes()
            if hashlib.sha256(data).hexdigest()!=record['sha256']:raise ValueError('File changed during update packaging')
            archive.writestr(record['path'],data)
        archive.writestr('BUILD_MANIFEST.json',json.dumps(target_manifest,indent=2)+'\n')
        archive.writestr('UPDATE_MANIFEST.json',json.dumps(patch,indent=2)+'\n')
        archive.writestr('README_UPDATE.txt',readme)
    with zipfile.ZipFile(partial) as archive:
        if archive.testzip():raise ValueError('Update CRC verification failed')
        if any(n.lower().endswith('.adx') or hyper_music(n) for n in archive.namelist()):raise ValueError('HYPER music payload is prohibited')
        # Overlay the real ZIP on the baseline manifest, without another disk
        # copy. Hash every delivered payload and prove all music is unchanged.
        installed=dict(baseline)
        for _,record in changes:
            data=archive.read(record['path'])
            if len(data)!=record['bytes'] or hashlib.sha256(data).hexdigest()!=record['sha256']:raise ValueError('Update payload verification failed')
            installed[record['path']]=record
        if installed!=target or any(installed[n]!=record for n,record in required_original_music.items()):raise ValueError('Cumulative overlay differs from its target')
        if any(installed[n]!=record for n,record in retained_hyper_music.items()):raise ValueError('Installed compact HYPER music changed')
    if partial.stat().st_size>512*1024*1024:raise ValueError('Update ZIP exceeds the 512 MiB delivery limit')
    partial.replace(args.output)
    result={'base_build':base_label,'base_update_number':base_update,'update_number':args.number,'source_checkpoint':args.source_checkpoint,
        'path':str(args.output.resolve()),'bytes':args.output.stat().st_size,'sha256':sha(args.output),
        'changed_payload_files':len(changes),'original_music_payload_files':0,'original_music_files_preserved':len(required_original_music),
        'compact_audio_preserved':bool(base.get('hyper_audio_compact')),
        'all_hyper_music_payload_files':0,'installed_hyper_music_files_preserved':len(retained_hyper_music),
        'zip_crc_verified':True,'all_changed_payload_sha256_verified':True,'cumulative_overlay_verified':True,
        'windows_runtime_verified':False,'changed_files':[record['path'] for _,record in changes]}
    (ROOT/'evidence/pa009_update_package.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))


if __name__=='__main__':main()
