#!/usr/bin/env python3
"""Package the explicitly authorized current Windows test collection."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import zipfile

ROOT = Path(__file__).resolve().parents[1]
READY = ['alpha2gold', 'alpha3', 'upper', 'hyper', 'max']

def digest(path):
    with path.open('rb') as source:
        return hashlib.file_digest(source, 'sha256').hexdigest()

def windows_x64(path):
    with path.open('rb') as source:
        head = source.read(64)
        if len(head) != 64 or head[:2] != b'MZ':
            raise ValueError('Windows PE executable required: ' + str(path))
        source.seek(struct.unpack_from('<I', head, 60)[0])
        if source.read(6) != b'PE\0\0\x64\x86':
            raise ValueError('Windows x64 executable required: ' + str(path))

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--exe', type=Path, required=True)
    ap.add_argument('--max-exe', type=Path, required=True)
    ap.add_argument('--runtime', type=Path, required=True)
    ap.add_argument('--output', type=Path, required=True)
    ap.add_argument('--anthology-disc', type=Path, help='Original CHD: stream verified HYPER music directly into the package')
    ap.add_argument('--build', default='PA009')
    ap.add_argument('--revision', type=int, default=1)
    ap.add_argument('--source-checkpoint', type=int)
    ap.add_argument('--music-part-mib',type=int,default=0,help='Normal, independently extractable ZIPs with bounded original-music bytes per part')
    ap.add_argument('--part-number',type=int,default=1)
    ap.add_argument('--list-parts',action='store_true')
    args = ap.parse_args()
    if not re.fullmatch(r'PA[0-9]+', args.build):
        raise ValueError('Expected PA build number')
    windows_x64(args.exe)
    windows_x64(args.max_exe)
    state = json.loads((ROOT/'evidence/project_checkpoint.json').read_text())
    source_version = args.source_checkpoint or state['master_source_current_version']
    sdk = ROOT/'third_party/RecompHostKit/vendor/windows'
    files = [(args.exe, 'AlphaAnthology.exe'), (args.max_exe, 'AlphaMax.exe'),
             (sdk/'bin/SDL3.dll', 'SDL3.dll'),
             (ROOT/'third_party/RecompHostKit/assets/Normal2x.filt', 'data/filters/Normal2x.filt')]
    for game in READY:
        folder = args.runtime/game
        needed = ['image.bin', 'files/flash/font/jpn0.pgf', 'files/disc/PSP_GAME/SYSDIR/BOOT.BIN'] if game == 'max' else ['program.bin', 'graphics.bin']
        if game=='hyper':
            needed += ['program_extra.bin','audio/commands.bin','audio/shouts.bin','audio/streams.json']
        elif game!='max':
            needed += ['sound_program.bin','samples.bin']
        if game == 'upper':
            needed.append('program_extra.bin')
        if not all((folder/name).is_file() for name in needed):
            raise ValueError('Incomplete runtime: ' + game)
        for path in sorted(folder.rglob('*')):
            rel = path.relative_to(folder)
            if path.is_file() and not (game == 'max' and rel.parts[:2] == ('files', 'ms')):
                if game=='hyper' and args.anthology_disc and path.suffix=='.adx':continue
                files.append((path, 'data/'+game+'/'+rel.as_posix()))
    hyper_streams=json.loads((args.runtime/'hyper/audio/streams.json').read_text())
    if len(hyper_streams)!=559 or len({r['index'] for r in hyper_streams})!=559:
        raise ValueError('Incomplete original HYPER music catalog')
    music_parts=[]
    if args.music_part_mib:
        if not args.anthology_disc or not 32<=args.music_part_mib<=480:
            raise ValueError('Multipart music packaging requires the original disc and a 32..480 MiB budget')
        budget=args.music_part_mib*1024*1024;group=[];used=0
        for record in hyper_streams:
            if record['size']>budget:raise ValueError('One music stream exceeds its ZIP budget')
            if group and used+record['size']>budget:music_parts.append(group);group=[];used=0
            group.append(record);used+=record['size']
        if group:music_parts.append(group)
        if not 1<=args.part_number<=len(music_parts)+1:raise ValueError('Invalid ZIP part number')
        if args.list_parts:
            print(json.dumps({'parts':1+len(music_parts),'core_files':len(files),
                'music_parts':[{'part':n+2,'streams':len(group),'original_bytes':sum(r['size'] for r in group)} for n,group in enumerate(music_parts)]},indent=2));return
    elif args.part_number!=1 or args.list_parts:raise ValueError('Select a music ZIP budget first')
    if not args.anthology_disc:
        for record in hyper_streams:
            path=args.runtime/'hyper/audio'/record['file']
            if not path.is_file() or path.stat().st_size!=record['size'] or digest(path)!=record['sha256']:
                raise ValueError('Missing/changed HYPER music; supply --anthology-disc: '+record['file'])
    if digest(args.runtime/'max/image.bin') != '83ac6c65003e034502a392703ded5c5bc5995b55b7d56a2706b15cd270ec28f5':
        raise ValueError('MAX source image identity differs')
    menu = ROOT/'cache/menu'
    files += [(p, 'data/menu/'+p.name) for p in sorted(menu.iterdir()) if p.is_file()]
    cards = [{'id':id, 'title':title, 'module':int(module), 'playable':ready == 'true'}
             for id,title,art,module,ready in re.findall(r'CollectionCard\{"([^"]+)","([^"]+)","([^"]+)",(\d+),(true|false)\}', (ROOT/'src/anthology_carousel.h').read_text())]
    expected = ['alpha','alpha2','zero2alpha','alpha2gold','alpha3','upper','hyper','max','gemfighter','gbc-alpha','gba-alpha3']
    if [c['id'] for c in cards] != expected or {c['id'] for c in cards if c['playable']} != set(READY):
        raise ValueError('Package roster differs from its native components')
    for folder,name in [('cps2recomp','CPS2Recomp'),('hsfa','HSFA'),('RecompHostKit','HostKit'),('psprecomp','PSPRecomp'),('atrac-standalone','ATRAC'),('ppsspp-font','PGF')]:
        base = ROOT/'third_party'/folder
        for path in sorted(base.glob('*')):
            if path.is_file() and (path.name.startswith(('LICENSE','COPYING','PROVENANCE')) or path.name == 'LOCAL_PATCHES.md'):
                files.append((path, 'licenses/'+name+'/'+path.name))
    files += [(p, 'licenses/HostKit/'+p.name) for p in sorted((ROOT/'third_party/RecompHostKit/licenses').glob('*')) if p.is_file()]
    files += [(p, 'licenses/HYPER_Reference/'+p.name) for p in sorted((ROOT/'third_party/hyper_checkpoint_reference/licenses').glob('*')) if p.is_file()]
    if len({name for _,name in files}) != len(files):
        raise ValueError('Duplicate package path')
    hyper_checks=state.get('hyper_frontend',{})
    if not hyper_checks.get('passed'):
        raise ValueError('HYPER frontend integration checks must pass before packaging')
    wide_checks=state.get('restored_arcade_widescreen',{})
    if not wide_checks.get('passed') or set(wide_checks.get('games',[]))!={'alpha3','upper','alpha2gold','hyper'}:
        raise ValueError('Restored native arcade widescreen checks must pass before packaging')
    manifest = {
        'build':args.build, 'revision':args.revision, 'source_checkpoint':source_version,
        'target':'Windows 10/11 x64', 'channel':'native development test collection',
        'playable_native_prototypes':READY, 'original_roster_integrated':len(READY),
        'original_roster_total':9, 'native_prototype_integration_remaining_percent':(9-len(READY))*100/9,
        'windows_runtime_verified':False, 'online_rollback_ready':False,
        'collection_menu':{'cards':cards,'carousel_cases_passed':state.get('menu_redesign',{}).get('carousel_navigation_cases_passed',hyper_checks.get('carousel_controls')),'upper_picker_cases_passed':8,
                           'max_launch_gameplay_return_verified_on_development_host':True,
                           'naomi_upper_linked':False,'art_side_inset_pixels':14,'art_top_inset_pixels':13},
        'video':{'arcade_original_source_size':[384,224],'arcade_native_wide_canvas':[512,224],
                 'arcade_pixel_aspect':[7,9],'arcade_native_logical_sprite_scale':1,
                 'arcade_wide_horizontal_scale_at_1080p':[15,4],
                 'arcade_wide_vertical_scale_at_1080p':[135,28],'output_default':[1920,1080],
                 'arcade_native_widescreen_active':True,
                 'anthology_widescreen_policy':'Shared native scene composition for all Anthology games; per-game content validation remains open',
                 'max_widescreen_policy':'Separate PSP native widescreen code; currently retains original Normal/Wide screen handling pending its dedicated adaptation',
                 'handheld_widescreen_applicable':False,
                 'default_filter':'Normal2x.filt','internal_bilinear':False,
                 'bilinear_only_explicit_user_choice':True,
                 'modes':['Wide','Authentic 4:3 / Normal','Integer pixels'],
                 'true_widescreen_adaptation_complete':False,
                 'filters':['Nearest','Normal 2x','Bilinear','Sharp bilinear','CRT']},
        'timing_targets':{'arcade_simulation_hz':[5963,100],'psp_simulation_hz':[60000,1001],'presentation_hz':[60,1]},
        'max':{'full_original_psp_game':True,'native_cpu_interpreter_fallbacks':0,
               'source_canvas_reader_checks':86033,'virtual_controller_checks':65609,
               'host_video_audio_controls_checks':30,'pcm_channel_mono_checks':413,
               'actual_game_audio_reached_sdl_streams':True,'physical_audio_verified':False,
               'savedata_backend_cold_reload_checks':1180,'original_game_created_save_verified':False,
               'complete_mode_content_acceptance':False},
        'hyper':{'original_anthology_audio':True,'audio_output_rate':48000,'sound_command_rows':4608,
                 'original_music_streams':len(hyper_streams),'original_music_bytes':sum(r['size'] for r in hyper_streams),
                 'original_music_sha256_verified':True,'decoder_ffmpeg_tracks_matched':3,
                 'audio_cold_restore_buffers_matched':90,'complete_content_acceptance':False},
        'pending':['Windows runtime and physical controller/audio validation','full game content/options audit',
                   'MAX original game-created save/cold load validation','MAX true 16:9 adaptation',
                   'hidden-console startup and post-delivery disc animations',
                   'Alpha, Alpha 2, Zero 2 Alpha and Gem Fighter','online rollback integration'],
        'files':[]
    }
    readme = f"""ALPHA ANTHOLOGY — WINDOWS TEST BUILD {args.build} revision {args.revision}

START
Extract the whole ZIP. Run Start_Alpha_Anthology.cmd.
Keep both EXE files, SDL3.dll and the data folder together.
Start_Alpha_3_MAX.cmd also opens MAX directly.

FIVE NATIVE PROTOTYPES
Street Fighter Alpha 3
Street Fighter Alpha 3 Upper — select the PlayStation 2 disc
Street Fighter Alpha 2 Gold
Hyper Street Fighter Alpha — original Anthology VERSUS, original audio
Street Fighter Alpha 3 MAX — the original PSP game, with its own modes

The carousel keeps all eleven approved cards. Alpha, Alpha 2,
Zero 2 Alpha and Gem Fighter remain in development. The Game Boy cards
are artwork entries. Upper's NAOMI disc stays unlinked.

This is a development test build. Both Windows x64 programs cross-build;
Windows runtime, physical controllers/audio and performance are unverified.
MAX passed an actual native carousel launch, arcade fight with SDL audio
output, clean exit and return to the collection on the development host.
The original PS2/PSP all-content and options audits are not complete.
Online rollback is not available yet. Original-roster development continues.
HYPER retains the original ADX music, announcers and Sony ADPCM voices/effects.
All 559 original music streams are included, with source SHA-256 verification.

VIDEO
Anthology Wide uses a native 512 x 224 scene compositor with the same
7:9 CPS-2 pixel aspect as authentic 4:3. The original 224 stage rows fill
the screen height. Stage maps and non-HUD objects expand horizontally;
no vertical padding or mirrored rows are added. Sprites retain native
coordinates; timer, portraits, names and meters form one centered HUD
group. Authentic 4:3 and square integer pixels use the original
384 x 224 raster. Display modes remain selectable while paused or after
loading a save. Full per-stage art and menu adaptation remains unfinished.
This shared native-widescreen model applies to every Anthology game as
it is integrated. MAX uses its separate PSP widescreen implementation;
its current screen handling retains the original Normal/Wide choice.
The Game Boy versions are cards only; widescreen does not apply to them.
Normal2x.filt duplicates pixels; its final sampler is nearest.
Internal bilinear is disabled. Bilinear or Sharp Bilinear applies only
when selected by the user. CRT and Nearest are also available.
MAX's dedicated true 16:9 adaptation will move its screen choices to the
overlay and remove its original Normal/Wide row when implemented.
Arcade timing targets 59.63 Hz; MAX targets the PSP's 60000/1001 Hz.
Presentation targets 60 Hz. These are not measured Windows performance claims.

CONTROLS
P1: arrows; Z X C = punches; V B N = kicks; Enter = Start.
P2 in the arcade games: W A S D; U I O = punches; J K L = kicks; Tab = Start.
Controllers: X Y LB / A B RB; D-pad or left stick moves.
MAX maps those six buttons to Square, Triangle, L / Cross, Circle, R.
Its original Button Config remains available. MAX currently uses one PSP
input port; its multiplayer/network adaptation is still pending.
Left/Right selects carousel cards; Enter/A launches. Up/Down selects
Options or Quit. Home/Guide opens the overlay; Escape opens it in play.
F11 toggles MAX fullscreen. Keyboard/gamepad remapping and hotplug are active.

SAVES
Settings and controller profiles live in the user's AlphaAnthology
application-data folder. Arcade games offer checksummed Save/Load State,
including HYPER's native audio playback state. Alpha 3, Upper and Gold also
retain their own records. MAX keeps its original SAVE/LOAD menu and a native
atomic file backend. Its backend passes separate-process cold-load checks;
actual original-game save creation and cold game loading remain to validate.
On MAX's first boot, if asked to start without auto-loading because no
SYSTEM DATA exists, choose Yes to continue.

Source and rebuild cache: Alpha_Anthology_Master_Source.zip checkpoint {source_version}.
"""
    readme += '''
CURRENT MENU AND FULL-WIDTH UPDATE
The supplied background, curved logo carousel, orange header, purple Game
row and smooth Noto Sans text are integrated. Navigation passes 51 cases;
Upper's version picker passes 8. Training remains explicitly unavailable.
Full-width native player movement, corner throws and projectile lifetime
checks pass for Alpha 3, Upper, Gold and HYPER. The super meters still use
the centered HUD group; their requested outer-edge placement remains queued.
The hidden-console startup is deferred from this test build at the user's
request. Disc animations and MAX true widescreen follow build delivery.
MAX currently uses its own original Normal/Wide screen handling.
'''
    base_output=args.output
    if music_parts:
        total_parts=1+len(music_parts)
        part_names=[base_output.name]+[base_output.stem+f'_part{n}.zip' for n in range(2,total_parts+1)]
        manifest['package_parts']={'count':total_parts,'files':part_names,'ordinary_independent_zip_archives':True,
            'installation':'Extract every ZIP into the SAME destination folder; no joining tool is required.'}
        readme=f'''INSTALL ALL ZIP FILES
Download all {total_parts} ZIP files. Extract EVERY ZIP into the SAME destination,
for example C:\\Games\\AlphaAnthology. Merge the data folders.
Do not use five separate destination folders. No ZIP joining tool is needed.
Run Start_Alpha_Anthology.cmd from that common folder after all ZIPs finish.
The first ZIP holds the programs/game data; the remaining {total_parts-1} hold all
559 original HYPER music streams. All {total_parts} ZIP files are required.

'''+readme
        args.output=base_output.with_name(part_names[args.part_number-1])
    launch = '@echo off\r\ncd /d "%~dp0"\r\nAlphaAnthology.exe --data "data\\alpha3"\r\nif errorlevel 1 pause\r\n'
    max_launch = '@echo off\r\ncd /d "%~dp0"\r\nAlphaMax.exe --data "data\\max"\r\nif errorlevel 1 pause\r\n'
    args.output.parent.mkdir(parents=True,exist_ok=True)
    partial = args.output.with_suffix('.partial.zip')
    core=not music_parts or args.part_number==1
    selected_streams=hyper_streams if not music_parts else ([] if core else music_parts[args.part_number-2])
    part_files=[]
    with zipfile.ZipFile(partial,'w',zipfile.ZIP_DEFLATED,compresslevel=6,allowZip64=True) as archive:
        if core:
            for path,name in files:
                data = path.read_bytes();archive.writestr(name,data)
                manifest['files'].append({'path':name,'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest()})
            part_files.extend(manifest['files'])
            if music_parts:
                manifest['files'] += [{'path':'data/hyper/audio/'+r['file'],'bytes':r['size'],'sha256':r['sha256']} for r in hyper_streams]
        if args.anthology_disc and selected_streams:
            from chd_iso import ChdIso
            disc=ChdIso(args.anthology_disc)
            try:
                y=next(e for e in disc.entries if e['path']=='/Y_DATA.BIN')
                for n,record in enumerate(selected_streams,1):
                    data=disc.read(y['lba']*2048+record['offset'],record['size'])
                    if len(data)!=record['size'] or hashlib.sha256(data).hexdigest()!=record['sha256']:
                        raise ValueError('HYPER music source identity differs: '+record['file'])
                    name='data/hyper/audio/'+record['file'];archive.writestr(name,data)
                    manifest['files'].append({'path':name,'bytes':len(data),'sha256':record['sha256']})
                    part_files.append({'path':name,'bytes':len(data),'sha256':record['sha256']})
                    if n%25==0 or n==len(selected_streams):print(f'HYPER music ZIP {args.part_number}: {n}/{len(selected_streams)} verified and packaged',flush=True)
            finally:
                disc.fp.close()
        if core:
            archive.writestr('README.txt',readme)
            archive.writestr('Start_Alpha_Anthology.cmd',launch)
            archive.writestr('Start_Alpha_3_MAX.cmd',max_launch)
            archive.writestr('BUILD_MANIFEST.json',json.dumps(manifest,indent=2)+'\n')
        if music_parts:
            archive.writestr(f'{args.build}_PART_{args.part_number}.json',json.dumps({'build':args.build,'revision':args.revision,
                'source_checkpoint':source_version,'part':args.part_number,'total_parts':len(music_parts)+1,'files':part_files},indent=2)+'\n')
    with zipfile.ZipFile(partial) as archive:
        bad = archive.testzip()
        if bad:raise ValueError('Package CRC verification failed: '+bad)
    partial.replace(args.output)
    result = {'build':args.build,'revision':args.revision,'playable_native_prototypes':READY,
              'path':str(args.output.resolve()),'bytes':args.output.stat().st_size,'sha256':digest(args.output),
              'windows_execution_verified':False,'source_checkpoint':source_version,'files':len(part_files)+((5 if music_parts else 4) if core else 1),
              'crc_verified':True,'music_streams_verified':len(selected_streams),'music_original_bytes':sum(r['size'] for r in selected_streams)}
    if music_parts:
        result.update(part=args.part_number,total_parts=len(music_parts)+1)
        report=ROOT/f'evidence/{args.build.lower()}_package_parts.json'
        previous=json.loads(report.read_text()) if report.exists() else {'build':args.build,'revision':args.revision,'parts':{}}
        if previous['build']!=args.build or previous['revision']!=args.revision:raise ValueError('Previous part receipts identify another build')
        previous['parts'][str(args.part_number)]=result;report.write_text(json.dumps(previous,indent=2)+'\n')
    else:(ROOT/'evidence/windows_prototype_package.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))

if __name__ == '__main__':main()
