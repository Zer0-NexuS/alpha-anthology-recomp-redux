#!/usr/bin/env python3
"""Package complete compact HYPER X/Y audio and its small native player update."""
import argparse
import copy
import hashlib
import json
from pathlib import Path
import struct
import zipfile

from package_update import windows_x64

ROOT=Path(__file__).resolve().parents[1]

def digest(path):
    with path.open('rb') as source:return hashlib.file_digest(source,'sha256').hexdigest()

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--base',type=Path,required=True)
    ap.add_argument('--audio',type=Path,required=True)
    ap.add_argument('--part',type=int,required=True)
    ap.add_argument('--output-dir',type=Path,required=True)
    args=ap.parse_args()
    if args.base.suffix.lower()=='.json':base=json.loads(args.base.read_text())
    else:
        with zipfile.ZipFile(args.base) as archive:base=json.loads(archive.read('BUILD_MANIFEST.json'))
    if base['build']!='PA009' or base['revision']!=3 or base['update_number']!=2:
        raise ValueError('Requires installed PA009 revision 3 + updates 1 and 2')
    baseline={r['path']:r for r in base['files']}
    y=json.loads((args.audio/'compact_music.json').read_text());x=json.loads((args.audio/'compact_x.json').read_text())
    if not y['complete'] or y['output_channels']!=2 or len(y['files'])!=559 or len(x['files'])!=34 or not x['lossless']:
        raise ValueError('Incomplete compact audio catalog')
    payload=[(ROOT/'build/windows/AlphaAnthology.exe','AlphaAnthology.exe')]
    windows_x64(payload[0][0])
    if digest(ROOT/'build/windows/AlphaMax.exe')!=baseline['AlphaMax.exe']['sha256']:
        raise ValueError('Unrelated MAX binary changed')
    legacy=[]
    for kind,records in [('Y',y['files']),('X',x['files'])]:
        for record in sorted(records,key=lambda r:r['index']):
            original='data/hyper/audio/'+record['original_file']
            previous=baseline[original]
            if previous['bytes']!=record['original_bytes'] or previous['sha256']!=record['original_sha256']:
                raise ValueError('Original audio identity differs: '+original)
            path=args.audio/record['file']
            if path.stat().st_size!=record['bytes'] or digest(path)!=record['sha256']:
                raise ValueError('Compact audio identity differs: '+record['file'])
            payload.append((path,'data/hyper/audio/'+record['file']));legacy.append(previous)
    payload += [(args.audio/n,'data/hyper/audio/'+n) for n in ['compact_music.json','compact_x.json']]
    codecs=ROOT/'build/runtime/hyper/audio/codecs'
    payload += [(p,'data/hyper/audio/codecs/'+p.name) for p in sorted(codecs.iterdir()) if p.is_file()]
    # Put the player, codecs, all X banks and entry/battle music in the first
    # download. Every ZIP is still required for the complete original catalog.
    first_y={'Y_0001.aop','Y_0002.aop','Y_0013.aop','Y_0056.aop'}
    payload.sort(key=lambda item:(0 if item[1]=='AlphaAnthology.exe' else
        1 if not item[1].endswith('.aop') else
        2 if Path(item[1]).name in first_y else 3,item[1]))
    records=[{'path':name,'bytes':path.stat().st_size,'sha256':digest(path)} for path,name in payload]
    required=dict(baseline)
    for record in legacy:required.pop(record['path'])
    required.update({r['path']:r for r in records})
    target=copy.deepcopy(base)
    target.update(update_number=3,base_update_number=2,source_checkpoint=50,
        base_build='PA009 revision 3 + updates 1 and 2',cumulative_update=False,
        hyper_audio_compact=True,legacy_audio_files=legacy,
        files=[required[n] for n in sorted(required)])
    cleanup={'update_number':3,'y_files':559,'x_files':34,'new_files':records,'legacy_files':legacy}
    update={'update_number':3,'base_update_number':2,'source_checkpoint':50,'parts':5,
        'files':records,'optional_legacy_files':legacy,'y_channels':2,'x_lossless':True,
        'y_original_bytes':y['original_bytes'],'y_compact_bytes':y['compact_bytes'],
        'x_original_bytes':x['original_bytes'],'x_compact_bytes':x['compact_bytes'],
        'windows_gameplay_verified':False}
    # Edit the existing four original Y-audio archives in place, preserving
    # their source membership and version history. Keep the player and X audio
    # in the small first archive. No original game/disc inputs are replaced.
    entries={name:(path,name,record) for (path,name),record in zip(payload,records)}
    groups=[[entry for name,entry in entries.items() if not name.endswith('.aop')]]
    original_groups=[];group=[];used=0
    for record in sorted(y['files'],key=lambda r:r['index']):
        if group and used+record['original_bytes']>440*1024*1024:
            original_groups.append(group);group=[];used=0
        group.append(record);used+=record['original_bytes']
    if group:original_groups.append(group)
    if [len(g) for g in original_groups]!=[127,99,214,119]:raise ValueError('Original music archive membership differs')
    for group in original_groups:groups.append([entries['data/hyper/audio/'+r['file']] for r in group])
    if len(groups)!=5 or not 1<=args.part<=5:raise ValueError('Unexpected compact update partition')
    filename=f'PA009_Update_03_{args.part:02d}.zip'
    args.output_dir.mkdir(parents=True,exist_ok=True);output=args.output_dir/filename;partial=output.with_suffix('.partial.zip')
    readme='''PA009 UPDATE 03 - COMPACT STEREO Y AUDIO + LOSSLESS X AUDIO

REQUIRES your current PA009 installation with Updates 01 and 02 applied.
Download ALL FIVE ZIP files, PA009_Update_03_01.zip through _05.zip.
Extract ALL FIVE into the SAME game folder, containing AlphaAnthology.exe.
Merge data folders and replace matching files. No ZIP joining tool is needed.

Start HYPER and test Versus and Training. After testing, you can run
Apply_Audio_Update_03.cmd once to reclaim the old audio space. It verifies
every new file before
removing only replaced original audio files whose original hashes match.
Missing files or a bad checksum stop verification before any old audio removal.
User settings, saves, modified originals and other games are untouched.
After verification, start the game normally with Start_Alpha_Anthology.cmd.

All 559 required Y streams are included as high-quality 128 kbps VBR Opus,
stereo throughout, preserving original track lengths and loop positions.
All 34 X audio banks are included losslessly compressed; their original bytes,
effects and native channel mixing are preserved exactly.
The included native player supports both compact formats and original audio.
MAX and other game assets are unchanged. Logs identify PA009-update-3.

Local Versus/Training, loop and save checks pass. The owner's Windows gameplay
and remaining full-project content/performance/widescreen work remain open.
'''
    launcher='@echo off\r\npowershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Apply_Audio_Update_03.ps1"\r\nset "alpha_audio_result=%errorlevel%"\r\npause\r\nexit /b %alpha_audio_result%\r\n'
    with zipfile.ZipFile(partial,'w',zipfile.ZIP_DEFLATED,compresslevel=6,allowZip64=True) as archive:
        for path,name,record in groups[args.part-1]:archive.write(path,name)
        archive.writestr('BUILD_MANIFEST.json',json.dumps(target,indent=2)+'\n')
        archive.writestr('UPDATE_MANIFEST.json',json.dumps(update,indent=2)+'\n')
        archive.writestr(f'UPDATE_PART_{args.part}.json',json.dumps({'part':args.part,'total_parts':5,'files':[r for _,_,r in groups[args.part-1]]},indent=2)+'\n')
        archive.writestr('AUDIO_UPDATE_03.json',json.dumps(cleanup,indent=2)+'\n')
        archive.writestr('README_UPDATE_03.txt',readme)
        archive.writestr('Apply_Audio_Update_03.cmd',launcher)
        archive.write(ROOT/'tools/Apply_Audio_Update_03.ps1','Apply_Audio_Update_03.ps1')
    with zipfile.ZipFile(partial) as archive:
        if len(archive.namelist())!=len(set(archive.namelist())):raise ValueError('Duplicate ZIP path')
        expected={r['path']:r for _,_,r in groups[args.part-1]}
        for name in archive.namelist():
            data=archive.read(name)  # Verifies every ZIP CRC.
            if name in expected:
                r=expected[name]
                if len(data)!=r['bytes'] or hashlib.sha256(data).hexdigest()!=r['sha256']:
                    raise ValueError('Delivered payload identity differs')
        if any(n.endswith(('.adx','.raw')) for n in archive.namelist()):raise ValueError('Original audio entered compact update')
    if partial.stat().st_size>512*1024*1024:raise ValueError('ZIP exceeds transfer budget')
    partial.replace(output)
    result={'part':args.part,'total_parts':5,'path':str(output.resolve()),'bytes':output.stat().st_size,
        'sha256':digest(output),'payload_files':len(groups[args.part-1]),'all_zip_crc_and_payload_sha256_verified':True,
        'all_y_files':559,'all_x_files':34,'y_channels':2,'x_lossless':True,'windows_gameplay_verified':False}
    report=ROOT/'evidence/pa009_compact_audio_package.json'
    state=json.loads(report.read_text()) if report.exists() else {'update_number':3,'parts':{}}
    state['parts'][str(args.part)]=result;report.write_text(json.dumps(state,indent=2)+'\n')
    print(json.dumps(result,indent=2),flush=True)

if __name__=='__main__':main()
