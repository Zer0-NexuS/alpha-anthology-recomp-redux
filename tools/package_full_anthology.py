#!/usr/bin/env python3
"""Publish the complete Windows collection only after its release gates pass."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory, mkdtemp
from zipfile import ZIP_DEFLATED, ZipFile
from zlib import crc32

from build_cache_guard import sha, verify_link
from prepare_frontend_fonts import approved_fonts
from prepare_frontend_menu import MENU_MUSIC_NAME, MENU_MUSIC_SHA256
from prepare_startup_intro import verify as verify_startup_intro


ROOT = Path(__file__).resolve().parents[1]
EDITION_PLAYERS = {
    'alpha': 'AlphaAnthology.exe', 'alpha2': 'AlphaAnthology.exe',
    'alpha2gold': 'AlphaAnthology.exe', 'zero2alpha': 'AlphaAnthology.exe',
    'alpha3': 'AlphaAnthology.exe', 'upper-ps2': 'AlphaAnthology.exe',
    'hyper': 'AlphaAnthology.exe', 'hyper-max': 'AlphaAnthology.exe',
    'max-psp': 'AlphaMax.exe',
    'saturn-japanese': 'AlphaSaturn.exe', 'saturn-english': 'AlphaSaturn.exe',
    'cp-changer-usa': 'AlphaPublicity.exe', 'cp-changer-japan': 'AlphaPublicity.exe',
}
STAGE_REGRESSIONS = {
    'dark-ryu-lights', 'akuma-lights', 'sakura-truck', 'karin-truck', 'birdie-rail-boundaries',
    'adon-upper-right', 'charlie-cockpit', 'vega-boundaries', 'ken-waterfalls', 'chun-li-blank-tiles',
    'max-sagat-statue-and-left-edge',
}
DHALSIM_CAMERA_STOPS = {
    'alpha2': (442, 454, 466), 'alpha2gold': (442, 454, 466), 'zero2alpha': (442, 454, 466),
    'alpha3': (367, 447, 528), 'upper-ps2': (367, 447, 528),
    'hyper-max': (367, 447, 528), 'max-psp': (367, 447, 528),
    'saturn-japanese': (376, 456, 536), 'saturn-english': (376, 456, 536),
}
PARTS = tuple(f'Alpha_Anthology_Windows_x64_Full_{n}_of_3.zip' for n in range(1, 4)) + (
    'Alpha_Anthology_Additional_Game_Data.zip',
)
SILENT_PARTS = tuple(f'Alpha_Anthology_Windows_x64_No_HYPER_Audio_{n}_of_2.zip' for n in range(1, 3))
RC1_PARTS = tuple(f'Alpha_Anthology_RC1_Windows_x64_No_HYPER_Audio_{n}_of_2.zip' for n in range(1, 3))
PLAYERS = {'AlphaAnthology.exe', 'AlphaSaturn.exe', 'AlphaMax.exe', 'AlphaPublicity.exe'}
OTHER_PLAYERS = {'AlphaDreamcast.exe', 'AlphaNaomi.exe'}
ARCADE = {'alpha', 'alpha2', 'alpha2gold', 'alpha3', 'upper', 'zero2alpha', 'hyper', 'hyper-max', 'gemfighter'}
SUITES = ('wide', '4x3', 'modes-wide', 'modes-4x3', 'hidden-wide', 'com-p1', 'com-p2',
          'battle-stages', 'stage-effects', 'legacy-versions', 'ingrid-portraits', 'alpha3-versus-wipes',
          'alpha3-maps', 'hyper-announcements', 'power-meter-gradients')
ART = {
    'data/menu/hyper-max-logo.rgba': 'e0a239f6b5dccc69151e01340d9e9e5bf489cf2c9471744a76229111acd3da31',
    'data/hyper-max/max-title-badge.rgba': 'ec9ac9f8856c8457ece1ab97bc95b3bf24878dac4e7942d902a6b0cabc163117',
}
RC1_BEZEL = 'data/menu/anthology-bezel.png'
RC1_BEZEL_SHA256 = '87b9f6818be2825d0b50c55a65c8fd43ee7a521cf79f0d7126456306bf5b1d3d'
MENU_MUSIC = 'data/menu/' + MENU_MUSIC_NAME
HYPER_MAX_PROGRAM = 'fdfbc649449808864e1fa3f9d4192691a2510c5f35490b9873b3559bc1fd828c'
SYSTEM_DLLS = set('advapi32 avicap32 bcrypt comctl32 comdlg32 crypt32 d3d11 d3dcompiler_47 dbghelp '
                  'dinput8 dnsapi dsound dwmapi dxgi gdi32 glu32 hid imm32 iphlpapi kernel32 mpr msimg32 '
                  'msvcrt netapi32 ole32 oleaut32 opengl32 setupapi shell32 shlwapi user32 userenv uxtheme '
                  'version winhttp winmm ws2_32 xinput9_1_0'.split())
GENERATED = {'BUILD_MANIFEST.json', 'README.md', 'Verification/Release_Checks.json'}


def need(condition, problem):
    if not condition:
        raise ValueError(problem)


def checked_run(command, log, marker=None, timeout=360, env=None):
    log.parent.mkdir(parents=True, exist_ok=True)
    with log.open('w', encoding='utf-8') as stream:
        subprocess.run(list(map(str, command)), cwd=ROOT, stdout=stream, stderr=subprocess.STDOUT,
                       check=True, timeout=timeout, env=env)
    text = log.read_text(encoding='utf-8')
    need(marker is None or marker in text, f'Expected success result missing in {log}')
    print(f'Passed {log.stem}', flush=True)
    return text


def windows_imports(path, readobj, gui=False):
    with path.open('rb') as stream:
        dos = stream.read(64)
        need(len(dos) == 64 and dos[:2] == b'MZ', f'Invalid PE header in {path}')
        stream.seek(struct.unpack_from('<I', dos, 60)[0])
        pe = stream.read(108)
        need(len(pe) == 108 and pe[:6] == b'PE\0\0d\x86' and pe[24:26] == b'\x0b\x02',
             f'Expected Windows x64 in {path}')
        if gui:
            need(struct.unpack_from('<H', pe, 92)[0] == 2, f'Expected a Windows GUI executable in {path}')
    listing = subprocess.check_output([str(readobj), '--coff-imports', str(path)], text=True)
    reported = set(re.findall(r'^  Name: (.+\.dll)\s*$', listing, re.MULTILINE | re.IGNORECASE))
    sibling_files = {p.name.casefold() for p in path.parent.iterdir() if p.is_file()}
    missing = []
    for name in sorted(reported):
        key = name.casefold()
        system = key.removesuffix('.dll') in SYSTEM_DLLS or key.startswith(('api-ms-win-', 'ext-ms-win-'))
        if not system and key not in sibling_files:
            missing.append(name)
    need(not missing, f'Missing Windows dependencies for {path.name}: {", ".join(missing)}')
    return sorted(reported)


def check_soundtrack(audio):
    index = json.loads((audio / 'streams.json').read_text())
    compact = [Path(row['file']).with_suffix('.aop').name for row in index]
    need(len(compact) == len(set(compact)) == 559, f'Incomplete or duplicate music index in {audio}')
    need(set(compact) == {p.name for p in audio.glob('*.aop')}, f'Indexed tracks missing in {audio}')
    for name in compact:
        path = audio / name
        with path.open('rb') as stream:
            header = stream.read(128)
            need(len(header) == 128 and header[:16] == b'AOPUS01\0' + struct.pack('<II', 1, 2),
                 f'Invalid stereo Opus stream {path}')
            count = struct.unpack_from('<I', header, 32)[0]
            payload = struct.unpack_from('<I', header, 44)[0]
            header_crc, table_crc = struct.unpack_from('<II', header, 120)
            need(0 < count <= 30001 and crc32(header[:120]) == header_crc,
                 f'Invalid Opus stream header checksum in {path}')
            table = stream.read(count * 4)
            need(len(table) == count * 4 and crc32(table) == table_crc and
                 path.stat().st_size == 128 + len(table) + payload, f'Invalid Opus packet span in {path}')
            sizes = struct.unpack(f'<{count}I', table)
            need(all(0 < n <= 65536 for n in sizes) and sum(sizes) == payload,
                 f'Opus packet sizes differ in {path}')
    return len(compact)


def check_install(install, readobj, no_hyper_audio=False, no_music=False):
    verify_startup_intro(install/'data/menu/SFAA-Intro.mp4')
    from verify_release_inventory import verify_players
    from verify_release_visuals import verify_labels
    verify_players(install)
    verify_labels(install)
    for relative, digest in ART.items():
        need(sha(install / relative) == digest, f'Approved artwork differs in {relative}')
    if no_music:
        need(not (install / MENU_MUSIC).exists() and
             not any((install/'data/max/files/disc/PSP_GAME/USRDIR/usa/bgm').glob('*')),
             'The music-free install contains a loose music file')
    else:
        need(sha(install / MENU_MUSIC) == MENU_MUSIC_SHA256, 'The carousel MP3 is missing or differs')
    for key in ARCADE:
        game = install / 'data' / key
        for name in ('program.bin', 'graphics.bin', 'tables/carte.txt'):
            path = game / name
            need(path.is_file() and path.stat().st_size, f'Missing required game data in {path}')
    max_data = install / 'data/hyper-max'
    for name in ('native-options/hyper.module', 'native-options/hyper-frames.bin', 'native-options/icons.rgba',
                 'native-options/background.rgba', 'native-options/font.rgba', 'native-options/system.elf',
                 'native-options/resident.module'):
        path = max_data / name
        need(path.is_file() and path.stat().st_size, f'Missing HYPER MAX launch data in {name}')
    for name, size, digest in (
        ('program.bin', 0x400000, HYPER_MAX_PROGRAM),
        ('program_extra.bin', 0xAF0000, '1898db7d886e27adac5de309862eac68fa07611fd777189aaf854580b88e14bc'),
        ('graphics.bin', 0x6000000, 'f9ce311d11acb326c5ff70ac0b859bc6ae2573cb1d7c85736904212a4bc03c53'),
    ):
        path = max_data / name
        need(path.stat().st_size == size and sha(path) == digest, f'HYPER MAX payload differs in {name}')
    if not no_hyper_audio:
        for name in ('audio/commands.bin', 'audio/shouts.bin', 'audio/Y_0586.aop', 'native-options/menu-sfx.pcm'):
            path = max_data / name
            need(path.is_file() and path.stat().st_size, f'Missing HYPER MAX audio resource in {name}')
        with (max_data / 'voices.bin').open('rb') as stream:
            need(stream.read(8) == b'HMAXVOC1', 'The HYPER MAX voice bank is invalid')
    launcher = (install / 'AlphaAnthology.exe').read_bytes()
    for marker in (HYPER_MAX_PROGRAM, 'MAX Fan Edition', 'hyper-max-logo.rgba'):
        need(marker.encode() in launcher, f'The collection executable is missing {marker}')
    fonts = approved_fonts()
    for name in sorted(PLAYERS):
        image = launcher if name == 'AlphaAnthology.exe' else (install/name).read_bytes()
        for font in ('menu_font.font', 'menu_font_small.font'):
            need(fonts[font] in image, f'{name} is missing the approved {font} atlas')
    imports = {}
    for name in sorted(PLAYERS | OTHER_PLAYERS | {'SDL3.dll'}):
        imports[name] = windows_imports(install / name, readobj, gui=name.endswith('.exe'))
    tracks = {}
    for name in ('hyper', 'hyper-max'):
        audio = install / 'data' / name / 'audio'
        if no_hyper_audio:
            need(not audio.exists() and not (audio.parent/'voices.bin').exists() and
                 not (audio.parent/'native-options/menu-sfx.pcm').exists(), f'Unexpected sound payload in {name}')
            continue
        tracks[name] = check_soundtrack(audio)
        for library in ('libopus-0.dll', 'libssp-0.dll'):
            path = audio / 'codecs' / library
            imports[path.relative_to(install).as_posix()] = windows_imports(path, readobj)
    return {'windows_imports': imports, 'indexed_stereo_tracks': tracks, 'hyper_audio_included': not no_hyper_audio}


def check_silent_hyper(install, work, replay):
    verify_link(replay)
    env = dict(os.environ, ALPHA_AUDIT_REQUIRE_SILENCE='1', ALPHA_AUDIT_STAGE_SWEEP='1')
    outcomes = {}
    for name, recording in (('hyper', '0.txt'), ('hyper-max', '11.txt')):
        log = work / (name + '-without-audio.log')
        result = checked_run([replay, install/'data'/name, ROOT/'tests/hyper_reference_inputs'/recording,
                              work/'silent-battles'/name, '4900'], log, 'HYPER_SILENT_BATTLE ' + name + ' fields=', env=env)
        need('RETAIL_STAGE_REPLAY captures=3' in result, f'Incomplete silent battle in {name}')
        outcomes[name] = sha(log)
    return outcomes


def check_carousel(install, work, sdk, sodium, music_reference=None):
    host = ROOT/'third_party/RecompHostKit'
    library = sdk/'lib/libSDL3.so.0'
    command = ['c++', '-std=c++20', '-O2', '-I'+str(ROOT/'src'), '-I'+str(host/'include'),
               '-I'+str(sdk/'include'), str(ROOT/'tests/collection_release.cpp')]
    command.extend(str(host/'src'/name) for name in ('game.cpp', 'menu.cpp', 'overlay_sdl.cpp'))
    binary = work/'collection-release'
    subprocess.run([*command, str(library), str(sodium), '-Wl,-rpath,'+str(library.parent),
                    '-o', str(binary)], check=True)
    data = install/'data/menu'
    fallback = work/'menu-without-logo'
    fallback.mkdir()
    for file in data.iterdir():
        if file.name != 'hyper-max-logo.rgba':
            (fallback/file.name).symlink_to(file)
    capture = work/'Hyper_MAX_Carousel.bmp'
    log = work/'collection-release.log'
    result = checked_run([binary, data, fallback, capture], log, 'HYPER MAX carousel artwork passed')
    need('Collection startup and identity clocks passed' in result, 'Collection clock proof missing')
    need('Game exit confirmation defaults to No and closes once on Yes' in result, 'Exit confirmation proof missing')
    music = work/'menu-music-check'
    subprocess.run(['c++', '-std=c++20', '-O2', '-I'+str(ROOT/'src'), '-I'+str(sdk/'include'),
                    str(ROOT/'tests/menu_music.cpp'), str(ROOT/'src/menu_music.cpp'), str(library),
                    '-Wl,--wrap=SDL_PutAudioStreamData,--wrap=SDL_SetAudioStreamGain,--wrap=SDL_DestroyAudioStream',
                    '-Wl,-rpath,'+str(library.parent), '-o', str(music)], check=True)
    inputs = [install/MENU_MUSIC] if music_reference is None else [music_reference, install/MENU_MUSIC]
    checked_run([music, *inputs], work/'menu-music.log', 'Menu music replay passed',
                env=dict(os.environ, SDL_AUDIO_DRIVER='dummy'))
    return {'collection_startup_clock': True, 'hyper_max_carousel_capture_sha256': sha(capture),
            'exit_confirmation': True, 'menu_music_replay': True}


def check_retail_evidence(install, audit, reviewed_players=None):
    report = json.loads(audit.read_text())
    editions = report['editions']
    need(set(editions) == set(EDITION_PLAYERS), 'The visual audit must cover every Alpha edition and region')
    inventory = ROOT/'reference/retail_stage_inventories.json'
    need(inventory.is_file(), 'The retail stage inventory has not been recorded')
    original_inputs = json.loads(inventory.read_text())
    missing = set(EDITION_PLAYERS) - set(original_inputs)
    need(not missing, f'Missing retail stage inventories for {", ".join(sorted(missing))}')

    def check_capture(capture):
        shown = (audit.parent / capture['path']).resolve()
        need(shown.is_relative_to(audit.parent.resolve()), 'Capture is outside its audit directory')
        need(shown.is_file() and sha(shown) == capture['sha256'], f'Capture is missing or changed: {shown}')

    checked = 0
    for edition, player in EDITION_PLAYERS.items():
        result = editions[edition]
        expected_player = reviewed_players[player] if reviewed_players else sha(install/player)
        need(result['player_sha256'] == expected_player, f'Stale visual audit for {edition}')
        stages = result['stages']
        expected = original_inputs[edition]
        need(expected and set(stages) == set(expected), f'Stage coverage is incomplete for {edition}')
        for stage, images in stages.items():
            need(set(images) == {'left', 'center', 'right'}, f'Missing camera position in {edition}/{stage}')
            for position, capture in images.items():
                need(capture['visual_review_passed'] is True, f'Visual review is open for {edition}/{stage}')
                if edition.startswith('cp-changer-'):
                    need(capture.get('fighter_tile_layout_matches_center') is True,
                         f'Missing intact fighter sprite verification in {edition}/{stage}')
                    first, second = sorted(capture['fighter_bounds'])
                    need(0 <= first[0] <= first[1] < second[0] <= second[1] < 512,
                         f'Clipped or overlapping CP Changer fighters in {edition}/{stage}')
                    need(capture['camera_actual'] == capture['camera_expected'],
                         f'Wrong CP Changer camera stop in {edition}/{stage}')
                if edition.startswith('saturn-') and stage == 't_hawk':
                    need(capture.get('camera_actual') == {'left': 336, 'center': 448, 'right': 560}[position],
                         f'T. Hawk’s arena travel is incomplete in {edition}')
                if edition == 'hyper-max' and stage == '37':
                    need(capture.get('camera_actual') == {'left': 408, 'center': 448, 'right': 488}[position],
                         'HYPER MAX casino camera moved outside its verified artwork')
                dhalsim_stage = 'dhalsim' if edition.startswith('saturn-') else '15'
                if stage == dhalsim_stage and edition in DHALSIM_CAMERA_STOPS:
                    stop = DHALSIM_CAMERA_STOPS[edition][('left', 'center', 'right').index(position)]
                    tolerance = 2 if edition == 'max-psp' and position == 'center' else 0
                    need(abs(capture['camera_actual'] - stop) <= tolerance,
                         f'Dhalsim camera changed in {edition}/{position}')
                if edition == 'max-psp' and stage in {'5','22'}:
                    stop = {'left': 384, 'center': 480, 'right': 576}[position]
                    tolerance = 2 if position == 'center' else 0
                    need(abs(capture['camera_actual'] - stop) <= tolerance,
                         f'MAX camera moved outside its verified artwork in stage {stage}')
                check_capture(capture)
                checked += 1
    defects = report['reported_defects']
    need(set(defects) == STAGE_REGRESSIONS and all(value['passed'] is True for value in defects.values()),
         'An explicitly reported stage defect is still open')
    for value in defects.values():
        check_capture(value)
    audio = report['saturn_audio']
    expected_player = reviewed_players['AlphaSaturn.exe'] if reviewed_players else sha(install/'AlphaSaturn.exe')
    need(audio['player_sha256'] == expected_player, 'Stale Saturn audio verification')
    cues = audio['cues']
    need(set(cues) == {'intro', 'start', 'menu'}, 'The Saturn intro and both menu cues require verification')
    for name, cue in cues.items():
        need(cue['sample_count_matches_retail'] is True and cue['sync_verified'] is True and
             cue['tails_verified'] is True, f'Saturn audio verification is open for {name}')
        check_capture(cue)
    return {'edition_stage_positions_reviewed': checked, 'retail_audit_sha256': sha(audit)}


def check_rc1_evidence(install, audit, proof, receipts):
    qa = json.loads(proof.read_text())
    players = {name: r['artifact_sha256'] for name, r in receipts.items()}
    need(qa['player_sha256'] == players and qa['stage_audit_sha256'] == sha(audit),
         'RC1 evidence belongs to a different build or stage audit')
    need(sha(install/RC1_BEZEL) == RC1_BEZEL_SHA256, 'Missing or incorrect RC1 bezel asset')
    need(set(qa['checks']) == {'saturn_select', 'saturn_audio', 'hyper_transition', 'hyper_max_transition',
                               'gold_speed', 'upper_layout', 'bezel', 'stage_regressions'} and
         all(row['passed'] is True for row in qa['checks'].values()), 'RC1 regression checks are incomplete')
    for name, row in qa['files'].items():
        path = (proof.parent/name).resolve()
        need(path.is_relative_to(proof.parent.resolve()) and path.is_file() and sha(path) == row,
             f'Missing or changed RC1 evidence: {name}')
    reports = check_retail_evidence(install, audit, qa['previous_player_sha256'])
    reports.update(rc1_evidence_sha256=sha(proof), rc1_checks=qa['checks'],
                   previously_reviewed_players=qa['previous_player_sha256'])
    return reports


def check_saturn_paced_audio(install, work, readobj):
    program = work/'saturn-paced-audio'
    includes = ['/tmp/alpha-saturn-reference/include', ROOT/'src/saturn',
                ROOT/'third_party/SaturnRecomp/runner/include', ROOT/'third_party/SaturnRecomp/recompiler/include']
    subprocess.run(['cc', '-std=gnu11', '-O2', '-ffunction-sections', '-fdata-sections',
                    *['-I'+str(path) for path in includes], str(ROOT/'tests/saturn_paced_audio.c'),
                    '-Wl,--gc-sections', '-o', str(program)], check=True)
    checked_run([program], work/'saturn-paced-audio.log', 'retains every stereo frame')
    imports = subprocess.check_output([str(readobj), '--coff-imports', str(install/'AlphaSaturn.exe')], text=True)
    need('SDL_ClearAudioStream' not in imports, 'Saturn player can discard queued audio')


def check_publicity_stage_sprites(install, work, jobs):
    checked_run(['python3', ROOT/'tools/build_publicity.py', '--jobs', str(jobs),
                 '--test-source', 'tests/publicity_retail_stages.cpp'],
                work/'publicity-stage-sprite-build.log')
    probe = ROOT/'build/publicity_native/publicity_retail_stages'
    verify_link(probe)
    game = install/'data/publicity/sfzch.zip'
    routes = [(region, stage) for region in ('usa', 'japan') for stage in range(13)]
    with TemporaryDirectory(prefix='publicity-captures-', dir=work) as temp:
        def run_route(route):
            region, stage = route
            stem = f'publicity-{region}-{stage:02d}'
            log = work/(stem + '.log')
            trace = checked_run([probe, game, stage, region, Path(temp)/stem], log)
            matched = {line.split()[0] for line in trace.splitlines() if 'sprite_tiles=matched' in line}
            need(matched == {'left', 'center', 'right'}, f'Incomplete CP Changer fighter tile checks in {stem}')
            return stem, sha(log)

        with ThreadPoolExecutor(max_workers=jobs) as pool:
            results = dict(pool.map(run_route, routes))
    return {'probe_sha256': sha(probe), 'stage_checks': results, 'camera_positions': 3 * len(results)}


def gameplay_gates(install, work, replay, jobs):
    verify_link(replay)
    saves = work / 'saves'
    saves.mkdir(parents=True)
    save_test = work / 'save-isolation'
    subprocess.run(['c++', '-std=c++20', '-I'+str(ROOT.parent),
                    str(ROOT/'tests/check_hyper_max_save_paths.cpp'), '-o', str(save_test)], check=True)
    checked_run([save_test, saves], work/'save-isolation.log')

    only_max = work / 'isolated-games'
    only_max.mkdir()
    (only_max/'hyper-max').symlink_to((install/'data/hyper-max').resolve(), target_is_directory=True)

    def run_suite(suite):
        data = install/'data' if suite in ('alpha3-versus-wipes', 'alpha3-maps', 'hyper-announcements') else only_max/'hyper-max'
        return checked_run([replay, data, work/'frames'/suite, suite],
                           work/f'hyper-max-{suite}.log', f'HYPER_MAX_SUITE {suite} pass')

    with ThreadPoolExecutor(max_workers=jobs) as pool:
        list(pool.map(run_suite, SUITES))
    projection_test = work / 'max-camera'
    subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                    '-I'+str(ROOT/'cache/max/native_layout'), str(ROOT/'tests/max_background_view_shift.c'),
                    '-o', str(projection_test)], check=True)
    maximum = json.loads(checked_run([projection_test], work/'max-camera.log'))
    need(maximum['passed'] and maximum['full_view_width'] == 512 and
         maximum['original_stage_profiles'] == 42, 'MAX retail camera coverage changed')
    checked_run(['python3', ROOT/'tools/check_saturn_native_background.py'],
                work/'saturn-camera-and-shader.log', '"original_4_3_preserved": true')
    saturn = json.loads((ROOT/'evidence/saturn20/Native_Background_Contract.json').read_text())
    need(saturn['passed'] and saturn['sagat_statue_registered'] and saturn['foreground_marker_unchanged']
         and saturn.get('t_hawk_cloud_travel') is True and saturn.get('dhalsim_temple_travel') is True,
         'Saturn native background or foreground registration changed')
    checked_run(['python3', ROOT/'tools/check_publicity_shader_bindings.py', '--binary',
                 install/'AlphaPublicity.exe'], work/'publicity-shaders.log', '"executable_program_bytes_checked": true')
    publicity = check_publicity_stage_sprites(install, work, jobs)
    matches = {suite: sha(work/f'hyper-max-{suite}.log') for suite in SUITES}
    return {'hyper_max_suites': matches, 'native_probe_sha256': sha(replay),
            'separate_save_paths': True, 'max_camera': maximum, 'saturn_background': saturn,
            'cp_changer_shader_binding': True, 'cp_changer_stage_sprites': publicity,
            'windows_desktop_execution': False}


def read_release_parts(inputs):
    groups = {}
    paths = set()
    for name in PARTS:
        with ZipFile(inputs / name) as archive:
            members = []
            for item in archive.infolist():
                if item.is_dir() or item.filename in GENERATED:
                    continue
                path = item.filename
                need(path.casefold() not in paths and not Path(path).is_absolute() and
                     '..' not in Path(path).parts and '\\' not in path and ':' not in path,
                     f'Duplicate or invalid archive member {path}')
                paths.add(path.casefold())
                members.append(path)
            groups[name] = members
    return groups


def hyper_audio_member(relative):
    for title in ('hyper', 'hyper-max'):
        root = f'data/{title}/'
        if relative.startswith(root+'audio/') or relative in (root+'voices.bin', root+'native-options/menu-sfx.pcm'):
            return True
    return False


def package(args):
    mappings = dict(args.player)
    need(len(args.player) == len(mappings) and set(mappings) == PLAYERS,
         'Provide all four rebuilt Windows player executables')
    receipts = {name: verify_link(path) for name, path in mappings.items()}
    groups = read_release_parts(args.inputs)
    if args.no_hyper_audio:
        need(args.stage_replay is not None, 'Provide the native stage replay for both silent HYPER variants')
        parts = RC1_PARTS if args.rc1_proof else SILENT_PARTS
        groups = dict(zip(parts, ([path for path in groups[PARTS[0]] if not hyper_audio_member(path)],
                                  [path for name in PARTS[1:] for path in groups[name] if not hyper_audio_member(path)])))
        if args.rc1_proof and RC1_BEZEL not in groups[parts[0]]:
            groups[parts[0]].append(RC1_BEZEL)
    if not any(MENU_MUSIC in members for members in groups.values()):
        groups[next(iter(groups))].append(MENU_MUSIC)
    args.work.mkdir(parents=True, exist_ok=True)
    args.work = Path(mkdtemp(prefix='release-', dir=args.work))
    with TemporaryDirectory(prefix='install-', dir=args.work) as folder:
        staged = Path(folder)
        if args.no_hyper_audio:
            for members in groups.values():
                for path in members:
                    if path in mappings:
                        continue
                    local = staged/path
                    local.parent.mkdir(parents=True, exist_ok=True)
                    local.symlink_to((args.install/path).resolve())
        else:
            for child in args.install.iterdir():
                if child.name not in mappings:
                    (staged/child.name).symlink_to(child.resolve(), target_is_directory=child.is_dir())
        for name, path in mappings.items():
            (staged/name).symlink_to(path)
            need(sha(staged/name) == receipts[name]['artifact_sha256'], f'Installed executable differs in {name}')
        args.install = staged
        package_staged(args, receipts, groups)


def package_staged(args, receipts, groups):
    report = check_install(args.install, args.readobj, args.no_hyper_audio)
    report.update(check_carousel(args.install, args.work, args.sdk, args.sodium))
    check_saturn_paced_audio(args.install, args.work, args.readobj)
    if args.no_hyper_audio:
        report['silent_hyper_battles'] = check_silent_hyper(args.install, args.work, args.stage_replay)
    report.update(gameplay_gates(args.install, args.work, args.replay, args.jobs))
    if args.rc1_proof:
        report.update(check_rc1_evidence(args.install, args.retail_audit, args.rc1_proof, receipts))
    else:
        report.update(check_retail_evidence(args.install, args.retail_audit))
    report['rebuilt_executables'] = {name: r['artifact_sha256'] for name, r in receipts.items()}
    report['passed'] = True
    file_rows = [dict(path=relative, archive=archive, bytes=(args.install/relative).stat().st_size,
                      sha256=sha(args.install/relative))
                 for archive, members in groups.items() for relative in members]
    hashes = {row['path']: row['sha256'] for row in file_rows}
    parts = tuple(groups)
    manifest = dict(build='Alpha Anthology Windows x64 full collection', archives=parts, files=file_rows,
                    native_game_data=sorted(ARCADE), original_media_required_for=['Saturn', 'Dreamcast', 'NAOMI'],
                    verification=report)
    manifest['release'] = 'RC1' if args.rc1_proof else 'full'
    args.output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix='.validated-release-', dir=args.output) as temp:
        candidate = Path(temp)
        written = parts if args.no_hyper_audio else parts[:1]
        for name in written:
            with ZipFile(candidate/name, 'w', ZIP_DEFLATED, compresslevel=4) as archive:
                for member in groups[name]:
                    archive.write(args.install/member, member)
                if name != parts[0]:
                    continue
                archive.writestr('BUILD_MANIFEST.json', json.dumps(manifest, indent=2)+'\n')
                archive.writestr('Verification/Release_Checks.json', json.dumps(report, indent=2)+'\n')
                extraction = ('Extract both ZIPs into the same folder.' if args.no_hyper_audio else
                              'Extract all three numbered ZIPs and Alpha_Anthology_Additional_Game_Data.zip into the same empty folder.')
                audio = ('HYPER and HYPER MAX play silently in a fresh installation. They use existing audio files when installed over a complete copy.\n\n'
                         if args.no_hyper_audio else '')
                rc1_notes = ('In 4:3, the supplied Anthology bezel is active by default. Use Video Options '
                             'to turn Bezel Art off. The game viewport is the same with either setting.\n\n'
                             if args.rc1_proof else '')
                header = '# Alpha Anthology RC1 — Windows x64' if args.rc1_proof else '# Alpha Anthology Windows x64'
                archive.writestr('README.md', header + '\n\n'
                                 + extraction + ' Run Start_Alpha_Anthology.cmd.\n\n' + audio
                                 + rc1_notes
                                 + 'Saturn, Dreamcast, and NAOMI use your original media. The HYPER MAX card '
                                 'shows MAX Fan Edition and uses its own save directory.\n\n'
                                 'The release checks cover the archived install, native gameplay, and camera '
                                 'behavior. Windows desktop execution and hardware verification remain pending.\n')
        from hashlib import file_digest
        for name in parts:
            package_path = candidate/name if name in written else args.inputs/name
            with ZipFile(package_path) as archive:
                files = [item.filename for item in archive.infolist() if not item.is_dir()]
                need(len(files) == len(set(files)) and set(files)-GENERATED == set(groups[name]),
                     f'Packaged file layout differs in {name}')
                for path in groups[name]:
                    with archive.open(path) as stream:
                        need(file_digest(stream, 'sha256').hexdigest() == hashes[path],
                             f'Archive payload differs from the tested install in {path}')
                for member in set(files) & GENERATED:
                    archive.read(member)
            print(f'Checked archive {name}', flush=True)
        for name in parts[len(written):]:
            source, destination = args.inputs/name, candidate/name
            if source.stat().st_dev == candidate.stat().st_dev:
                os.link(source, destination)
            else:
                shutil.copyfile(source, destination)
        for name in parts:
            (candidate/name).replace(args.output/name)
    print(f'Published {len(file_rows)} verified installation files in {len(parts)} archives.', flush=True)


def main():
    if sys.argv[1:2] == ['--rc123-developer']:
        from package_rc123_developer import main as package_rc123
        return package_rc123(sys.argv[2:])
    if sys.argv[1:2] == ['--disc-edition']:
        from package_disc_edition import main as package_discs
        return package_discs(sys.argv[2:])
    if sys.argv[1:2] == ['--rc11']:
        from package_rc11_revision import main as package_rc11
        return package_rc11(sys.argv[2:])
    if sys.argv[1:2] == ['--rc12-developer']:
        from package_rc12_developer import main as package_rc12
        return package_rc12(sys.argv[2:])
    if sys.argv[1:2] == ['--rc12-ready']:
        from package_rc12_ready import main as package_ready
        return package_ready(sys.argv[2:])
    if sys.argv[1:2] == ['--rc12-mix-candidate']:
        from package_rc12_mix_candidate import main as package_mix
        return package_mix(sys.argv[2:])
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('install', 'inputs', 'work', 'output', 'readobj', 'replay', 'sdk', 'sodium', 'retail-audit'):
        parser.add_argument('--'+name, required=True, type=lambda value: Path(value).resolve())
    parser.add_argument('--player', action='append', nargs=2, default=[], metavar=('NAME', 'EXE'))
    parser.add_argument('--jobs', type=int, default=3)
    parser.add_argument('--no-hyper-audio', action='store_true')
    parser.add_argument('--stage-replay', type=lambda value: Path(value).resolve())
    parser.add_argument('--rc1-proof', type=lambda value: Path(value).resolve())
    args = parser.parse_args()
    if args.rc1_proof and not args.no_hyper_audio:
        parser.error('RC1 archives omit HYPER audio')
    args.player = [(name, Path(path).resolve()) for name, path in args.player]
    package(args)


if __name__ == '__main__':
    main()
