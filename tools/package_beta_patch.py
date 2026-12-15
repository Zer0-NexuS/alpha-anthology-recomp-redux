#!/usr/bin/env python3
"""Package the current cumulative Windows patch over immutable Beta 01."""
from pathlib import Path, PurePosixPath
import argparse, copy, hashlib, json, struct, zipfile

ROOT=Path(__file__).resolve().parents[1]
BUILD='Alpha Anthology Beta 02 Patch 07'
BASE_SHA='50ccff63b38f9139b3320022f51c2bf6795500170d3c813ba355848519cf5dde'

def sha(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()

def windows(p):
    with p.open('rb') as f:
        head=f.read(64)
        if len(head)!=64 or head[:2]!=b'MZ':raise ValueError('Missing Windows component: '+str(p))
        f.seek(struct.unpack_from('<I',head,60)[0])
        if f.read(6)!=b'PE\0\0d\x86':raise ValueError('Expected Windows x64: '+str(p))

def forbidden(name):
    p=PurePosixPath(name.lower())
    return (p.parts[:3]==('data','hyper','audio') or
            p.suffix in {'.mp3','.amt','.aop','.azs','.adx','.opus','.ogg','.wav','.flac','.chd','.iso','.save','.sav','.bup','.eeprom'} or
            p.name in {'bios.bin','controllers.ini','max-settings.ini','stfalph3.sys'} or
            'savedata' in p.parts or 'ms' in p.parts)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--base',type=Path,default=ROOT.parent/'Alpha_Anthology_Beta_01_Windows_x64.zip')
    parser.add_argument('--output',type=Path,default=ROOT.parent/'Alpha_Anthology_Beta_02_Patch_07_Windows_x64.zip')
    a=parser.parse_args()
    if a.base.resolve()==a.output.resolve():raise ValueError('The delivered Beta 01 is immutable')
    if sha(a.base)!=BASE_SHA:raise ValueError('The exact delivered Beta 01 base is required')
    with zipfile.ZipFile(a.base) as z:base=json.loads(z.read('BUILD_MANIFEST.json'))
    if base['build']!='Alpha Anthology Beta 01':raise ValueError('Unexpected base build')
    baseline={r['path']:r for r in base['files']}
    if len(baseline)!=len(base['files']):raise ValueError('Duplicate baseline path')
    candidates={
        'AlphaAnthology.exe':ROOT/'build/windows/AlphaAnthology.exe',
        'AlphaMax.exe':ROOT/'build/max_windows/AlphaMax.exe',
        'AlphaSaturn.exe':ROOT/'build/saturn_windows/AlphaSaturn.exe',
        'AlphaNaomi.exe':ROOT/'build/naomi_windows/AlphaNaomi.exe',
        'data/naomi/upper/README.txt':ROOT/'data/naomi/upper/README.txt',
        'SDL3.dll':ROOT/'third_party/RecompHostKit/vendor/windows/bin/SDL3.dll',
        'data/max/files/disc/PSP_GAME/USRDIR/usa/data/memory_u.pac':ROOT/'cache/psp/ui/memory_u.pac',
    }
    for p in sorted((ROOT/'cache/menu').iterdir()):
        if p.is_file() and p.suffix in {'.rgba','.txt','.json'}:candidates['data/menu/'+p.name]=p
    for p in sorted((ROOT/'data/saturn').iterdir()):
        if p.name in {'english-3.0b.apatch','ENGLISH_TRANSLATION_CREDITS.txt'}:candidates['data/saturn/'+p.name]=p
    for name in ['AlphaAnthology.exe','AlphaSaturn.exe','AlphaMax.exe','AlphaNaomi.exe']:
        windows(candidates[name])
        label=b'Beta 02 Patch 07'
        if label not in candidates[name].read_bytes():raise ValueError('Stale component build label: '+name)
    candidates['licenses/A3MX/LICENSE']=ROOT/'third_party/a3mx_reference/LICENSE'
    for name in ['hle_sas.c','sas_reverb.c']:
        candidates['licenses/A3MX/Native_Audio_Source/'+name]=ROOT/'third_party/a3mx_reference/src/platform'/name
    for name in ['src/max_sas_adapter.h','tools/generate_max_sas.py']:
        candidates['licenses/A3MX/Native_Audio_Source/'+Path(name).name]=ROOT/name
    candidates['licenses/PSPRecomp/LOCAL_PATCHES.md']=ROOT/'third_party/psprecomp/LOCAL_PATCHES.md'
    candidates['licenses/DreamRecomp/LICENSE']=ROOT/'third_party/dream-recomp/LICENSE'
    candidates['licenses/DreamRecomp/NAOMI_UPPER.md']=ROOT/'docs/NAOMI_UPPER.md'
    for name in ['include/psprecomp/host_policy.h','src/hle/threadman.c','src/hle/misc.c']:
        candidates['licenses/PSPRecomp/Host_Wait_Source/'+Path(name).name]=ROOT/'third_party/psprecomp'/name
    candidates['licenses/PSPRecomp/Host_Wait_Source/max_host_wait.h']=ROOT/'src/max/host_wait.h'
    candidates['licenses/A3MX/Native_Layout_Source/draw_kinds.c']=ROOT/'third_party/a3mx_reference/src/core/object/draw_kinds.c'
    for name in ['src/max/native_stage_framing.h','src/max/native_view_shift.h','src/max/native_layout_adapter.h','src/max/scene_contract.h','tools/generate_max_native_layout.py']:
        candidates['licenses/A3MX/Native_Layout_Source/'+Path(name).name]=ROOT/name
    for name in ['stage_art_envelopes.h','stage_art_envelopes.json']:
        candidates['licenses/A3MX/Native_Layout_Source/'+name]=ROOT/'cache/max/native_layout'/name
    windows(candidates['SDL3.dll'])
    saturn=json.loads((ROOT/'evidence/saturn_windows_build.json').read_text())
    maximum=json.loads((ROOT/'evidence/max_native_windows_build.json').read_text())
    if sha(candidates['AlphaSaturn.exe'])!=saturn['sha256'] or not saturn['cpu_rasterizer_absent'] or not saturn['direct3d11_hardware_required']:raise ValueError('Saturn build report differs')
    if sha(candidates['AlphaMax.exe'])!=maximum['sha256'] or not maximum['native_layout'] or maximum['software_raster_symbols']:raise ValueError('MAX native GPU build report differs')
    naomi=json.loads((ROOT/'evidence/naomi_windows_build.json').read_text())
    native_session=json.loads((ROOT/'evidence/naomi_production_session.json').read_text())
    if (sha(candidates['AlphaNaomi.exe'])!=naomi['sha256'] or not naomi['passed'] or
        naomi['interpreter_fallback'] or naomi['bios_file_required'] or
        not native_session['passed'] or native_session['interpreted_sh4_instructions'] or
        not native_session['player_sources_match']):raise ValueError('NAOMI native production acceptance differs')
    for name in ['saturn_patch07/verification.json','naomi_frontend_hook.json']:
        if not json.loads((ROOT/'evidence'/name).read_text())['passed']:raise ValueError('Failed integration verification: '+name)
    for name in ['max_graphics_bridge.json','max_stage_edge_geometry.json','max_stage_envelope_checks.json','online/native_roster_rollback.json',
                 'max_kernel_services.json','max_view_shift.json','max_crash_regression/verification.json','max_native_layout/wipes/verification.json','max_native_layout/camera/verification.json']:
        if not json.loads((ROOT/'evidence'/name).read_text())['passed']:raise ValueError('Failed verification: '+name)
    if not json.loads((ROOT/'evidence/max_audio_repair/verification.json').read_text())['passed']:raise ValueError('MAX audio checks failed')
    if not json.loads((ROOT/'evidence/max_audio_akuma/verification.json').read_text())['passed']:raise ValueError('MAX Akuma story checks failed')
    backgrounds=json.loads((ROOT/'evidence/max_patch07/verification.json').read_text())
    if not backgrounds['passed'] or backgrounds['windows_executable_sha256']!=sha(candidates['AlphaMax.exe']):raise ValueError('MAX background checks differ from the player')
    payload={};target=copy.deepcopy(baseline)
    for name,p in sorted(candidates.items()):
        row=dict(path=name,bytes=p.stat().st_size,sha256=sha(p));target[name]=row
        if baseline.get(name)!=row:payload[name]=p.read_bytes()
    review={
        'Menu.png':'hostkit_menus/root.png',
        'MAX_Character_Select.png':'max_native_layout/roster/review_4.png',
        'MAX_X_V_Meters.png':'max_native_layout/free_battle/xv_review.png',
        'MAX_V_X_Meters.png':'max_native_layout/free_battle/vx_review.png',
        'MAX_Ryu_Stage.png':'max_native_layout/camera/ryu_stage.png',
        'MAX_Charlie_Stage.png':'max_native_layout/camera/charlie_stage.png',
        'MAX_Trolley_Before_After.png':'max_native_layout/trolley/before_after.png',
        'Startup_Sequence.png':'startup_sequence/Startup_Sequence_Review.png',
        'MAX_Current_Fixes.png':'max_patch07/MAX_Patch07_Review.png',
        'MAX_A_X_V_Transitions.png':'max_native_layout/wipes/A_X_V_transitions.png',
        'MAX_Intro_And_Game_Over.png':'max_crash_regression/intro_and_game_over.png',
        'NAOMI_Character_Select.png':'naomi_native_gpu/NAOMI_Character_Select.png',
        'NAOMI_Battle.png':'naomi_native_gpu/NAOMI_Battle.png',
        'Saturn_Current_Fixes.png':'saturn_patch07/Saturn_Patch07_Review.png',
    }
    for name,source in review.items():payload['Verification/'+name]=(ROOT/'evidence'/source).read_bytes()
    notes=(ROOT/'docs/BETA_02_PATCH_07_NOTES.txt').read_text()
    payload['READ_ME_BETA_02_PATCH_07.txt']=notes.encode()
    for name in ['verification.json','independent_music_decode.json','windows_dependencies.json']:
        payload['Verification/MAX_Audio_'+name]=(ROOT/'evidence/max_audio_repair'/name).read_bytes()
    for name in ['verification.json','story_music_decode.json','story_pcm_continuity.json','windows_dependencies.json','Akuma_Story_Music_Handoff.png']:
        payload['Verification/Akuma_Story/'+name]=(ROOT/'evidence/max_audio_akuma'/name).read_bytes()
    for name in ['verification.json','visual_sources.json','MAX_Patch07_Review.png']:
        payload['Verification/MAX_Patch07/'+name]=(ROOT/'evidence/max_patch07'/name).read_bytes()
    for name in ['max_stage_envelope_checks.json','max_scene_contract.json','max_startup_text_checks.json','beta02_patch07_windows_dependencies.json']:
        payload['Verification/MAX_Patch07/'+name]=(ROOT/'evidence'/name).read_bytes()
    for name in ['naomi_windows_build.json','naomi_production_session.json','naomi_frontend_hook.json','naomi_video_rate.json','naomi_launcher_checks.json']:
        payload['Verification/NAOMI/'+name]=(ROOT/'evidence'/name).read_bytes()
    for name in ['verification.json']:
        payload['Verification/Saturn_Patch07/'+name]=(ROOT/'evidence/saturn_patch07'/name).read_bytes()
    for name,data in payload.items():
        if forbidden(name):raise ValueError('Forbidden music, save or original media in patch: '+name)
        target[name]=dict(path=name,bytes=len(data),sha256=hashlib.sha256(data).hexdigest())
    changed=[dict(target[name],previous_sha256=baseline.get(name,{}).get('sha256')) for name in sorted(payload)]
    manifest=copy.deepcopy(base)
    manifest.update(build=BUILD,base_build=base['build'],base_archive_sha256=BASE_SHA,
        cumulative_patch=True,source_checkpoint=114,patch_number=7,windows_execution_verified=False,
        target_hz='59.637405',max_renderer='D3D11 hardware',max_native_layout=True,
        max_rollback_complete=False,saturn_rollback_complete=False,naomi_integration_complete=False,
        naomi_native_battle_verified=True,naomi_disc_hook_connected=True,
        naomi_widescreen_complete=False,naomi_rollback_complete=False,
        rollback_verified_variants=['alpha','alpha2','alpha2gold','alpha3','upper','hyper','zero2alpha','gemfighter'],
        online_relay='https://alpha-lobby-relay-production.up.railway.app',
        files=[target[n] for n in sorted(target)])
    patch=dict(build=BUILD,base_build=base['build'],base_archive_sha256=BASE_SHA,cumulative=True,
        hyper_audio_payloads=0,user_save_payloads=0,windows_execution_verified=False,
        installation='Extract beside AlphaAnthology.exe in the existing Beta 01 folder and replace files.',files=changed)
    output=a.output.resolve();output.parent.mkdir(parents=True,exist_ok=True);partial=output.with_suffix('.partial.zip')
    with zipfile.ZipFile(partial,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        for name,data in sorted(payload.items()):z.writestr(name,data)
        z.writestr('BUILD_MANIFEST.json',json.dumps(manifest,indent=2)+'\n')
        z.writestr('PATCH_MANIFEST.json',json.dumps(patch,indent=2)+'\n')
    with zipfile.ZipFile(partial) as z:
        if z.testzip() or len(z.namelist())!=len(set(z.namelist())):raise ValueError('ZIP CRC or duplicate member failure')
        installed=dict(baseline)
        for row in changed:
            data=z.read(row['path'])
            if len(data)!=row['bytes'] or hashlib.sha256(data).hexdigest()!=row['sha256']:raise ValueError('Changed payload differs: '+row['path'])
            installed[row['path']]=target[row['path']]
        if installed!=target:raise ValueError('Cumulative overlay differs')
        if any(forbidden(name) for name in z.namelist()):raise ValueError('Forbidden payload in ZIP')
    if partial.stat().st_size>512<<20:raise ValueError('Patch exceeds delivery limit')
    partial.replace(output)
    result=dict(build=BUILD,path=str(output),bytes=output.stat().st_size,sha256=sha(output),
        changed_payload_files=len(payload),files=[r['path'] for r in changed],zip_crc_verified=True,
        changed_payload_sha256_verified=True,cumulative_overlay_verified=True,hyper_audio_payloads=0,
        user_save_payloads=0,windows_execution_verified=False)
    (ROOT/'evidence/beta02_patch07_package.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))

if __name__=='__main__':main()
