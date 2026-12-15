"""Build RC1.1 owner archives from the content-verified RC1 menu installation."""

import argparse
from hashlib import file_digest
import json
from pathlib import Path
from tempfile import TemporaryDirectory, mkdtemp
from zipfile import ZIP_DEFLATED, ZipFile

from build_cache_guard import sha, verify_link
from package_full_anthology import (
    MENU_MUSIC, MENU_MUSIC_SHA256, RC1_BEZEL, RC1_BEZEL_SHA256, ROOT, SUITES,
    check_carousel, check_install, check_saturn_paced_audio, check_silent_hyper,
    hyper_audio_member, need,
)

BASE_MANIFESTS = {
    'BUILD_MANIFEST.json': '350b8fe727b02913713175cf6a60d1be81da2519ad27fb0be022902d49caaf38',
    'RC1_Menu_Update_Manifest.json': '6bdcd0cfbef18fe4d19a81626663cf5769b751ccf14d1535c999979a93676d82',
}
REBUILT = ('AlphaAnthology.exe', 'AlphaSaturn.exe', 'AlphaMax.exe')
PARTS = tuple(f'Alpha_Anthology_RC1.1_Windows_x64_No_Music_{i}_of_2.zip' for i in (1, 2))
PSP_MUSIC = 'data/max/files/disc/PSP_GAME/USRDIR/usa/bgm/'


def omitted(path):
    return path == MENU_MUSIC or path.startswith(PSP_MUSIC) or hyper_audio_member(path)


def baseline_rows(folder):
    entries = {}
    for manifest, checksum in BASE_MANIFESTS.items():
        path = folder / manifest
        need(sha(path) == checksum, f'Incorrect RC1 input manifest in {path}')
        for entry in json.loads(path.read_text())['files']:
            name = entry['path']
            relative = Path(name)
            need(not relative.is_absolute() and '..' not in relative.parts and '\\' not in name,
                 f'Unsafe installation path {name}')
            number = 1 if '_2_of_2.zip' in entry.get('archive', '') else 0
            entries[name] = (entry['sha256'], number)
    need(len({path.casefold() for path in entries}) == len(entries), 'Case-colliding RC1 file names')
    return entries


def read_proof(path, players):
    proof = json.loads(path.read_text())
    need(proof['executables'] == players, 'RC1.1 evidence identifies different executables')
    for relative, digest in proof['files'].items():
        evidence = (path.parent / relative).resolve()
        need(evidence.is_relative_to(path.parent.resolve()) and sha(evidence) == digest,
             f'RC1.1 evidence is missing or changed: {relative}')
    checks = proof['checks']
    for key in ('vega', 'sodom', 't_hawk', 'saturn_meter', 'saturn_sm5', 'hyper_opening', 'hyper_max_opening',
                'psp_battle_without_music', 'psp_battle_with_music'):
        need(checks[key]['passed'] is True, f'The RC1.1 regression check did not pass: {key}')
    for key in ('vega', 'sodom', 't_hawk'):
        stages = checks[key]['camera_x']
        need(len(stages) == 3 and stages[0] < stages[1] < stages[2], f'Incomplete camera travel in {key}')
    need(set(checks['hyper_max_suites']) == set(SUITES), 'HYPER MAX regression suites are incomplete')
    for suite, relative in checks['hyper_max_suites'].items():
        need(relative in proof['files'] and f'HYPER_MAX_SUITE {suite} pass' in (path.parent/relative).read_text(),
             f'HYPER MAX suite verification missing: {suite}')
    return proof


def make_stage(args, staged, players):
    rows = []
    for relative, (expected, part) in baseline_rows(args.baseline).items():
        source = args.players.get(relative)
        if source is None:
            source = args.baseline / relative
            need(sha(source) == expected, f'RC1 installation input changed: {relative}')
        if omitted(relative):
            continue
        target = staged / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        target.symlink_to(source)
        rows.append(dict(path=relative, archive=PARTS[part], bytes=source.stat().st_size,
                         sha256=players.get(relative, expected)))
    for file in ('credit.md', 'DISCLAIMER.md'):
        source = ROOT / file
        (staged / file).symlink_to(source)
        rows.append(dict(path=file, archive=PARTS[0], bytes=source.stat().st_size, sha256=sha(source)))
    return rows


def pack(staged, candidate, rows, report):
    manifest = dict(build='Street Fighter Alpha Anthology (RC1.1)', release='RC1.1', target='Windows 10/11 x64',
                    archives=list(PARTS), files=rows, verification=report,
                    original_media_required_for=['Saturn', 'Dreamcast', 'NAOMI'])
    for name in PARTS:
        with ZipFile(candidate / name, 'w', ZIP_DEFLATED, compresslevel=4) as archive:
            for row in rows:
                if row['archive'] == name:
                    archive.write(staged/row['path'], row['path'])
            if name == PARTS[0]:
                archive.write(ROOT/'docs/RC1_1_PLAYER_README.md', 'README.md')
                archive.writestr('BUILD_MANIFEST.json', json.dumps(manifest, indent=2)+'\n')
                archive.writestr('Verification/Release_Checks.json', json.dumps(report, indent=2)+'\n')


def check_extraction(candidate, destination, rows, readers):
    extras = {'README.md', 'BUILD_MANIFEST.json', 'Verification/Release_Checks.json'}
    for name in PARTS:
        expected = {row['path'] for row in rows if row['archive'] == name}
        if name == PARTS[0]:
            expected |= extras
        with ZipFile(candidate/name) as archive:
            members = archive.namelist()
            need(len(members) == len(set(members)) and set(members) == expected,
                 f'Archive inventory differs in {name}')
            archive.extractall(destination)
    for row in rows:
        with (destination/row['path']).open('rb') as stream:
            need(file_digest(stream, 'sha256').hexdigest() == row['sha256'],
                 'Extracted payload differs in '+row['path'])
    check_install(destination, readers, no_hyper_audio=True, no_music=True)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('baseline', 'work', 'output', 'readobj', 'stage-replay', 'sdk', 'sodium', 'proof'):
        parser.add_argument('--'+name, required=True, type=lambda value: Path(value).resolve())
    parser.add_argument('--player', action='append', nargs=2, default=[], metavar=('NAME', 'EXE'))
    args = parser.parse_args(argv)
    args.players = {name: Path(path).resolve() for name, path in args.player}
    need(len(args.player) == len(REBUILT) and set(args.players) == set(REBUILT), 'Provide all three RC1.1 players')
    players = {name: verify_link(binary)['artifact_sha256'] for name, binary in args.players.items()}
    proof = read_proof(args.proof, players)
    args.work.mkdir(parents=True, exist_ok=True)
    args.output.mkdir(parents=True, exist_ok=True)
    work = Path(mkdtemp(prefix='rc11-', dir=args.work))
    staged = work/'install'
    staged.mkdir()
    rows = make_stage(args, staged, players)
    need(sha(staged/RC1_BEZEL) == RC1_BEZEL_SHA256, 'RC1.1 bezel changed')
    need(sha(args.baseline/MENU_MUSIC) == MENU_MUSIC_SHA256, 'The reference menu music differs')
    report = check_install(staged, args.readobj, no_hyper_audio=True, no_music=True)
    report.update(check_carousel(staged, work, args.sdk, args.sodium, args.baseline/MENU_MUSIC))
    check_saturn_paced_audio(staged, work, args.readobj)
    report['saturn_paced_audio'] = True
    report['silent_hyper_battles'] = check_silent_hyper(staged, work, args.stage_replay)
    report['evidence'] = proof
    report['retail_visual_scope'] = 'RC1.1 changed scenes and stages plus the T. Hawk control route'
    report['windows_desktop_execution'] = False
    report['windows_pe_and_imports_checked'] = True
    report['separate_music_files_included'] = False
    report['clean_extraction_verified'] = True
    with TemporaryDirectory(prefix='.staged-rc11-', dir=args.output) as temporary:
        candidate = Path(temporary)
        pack(staged, candidate, rows, report)
        check_extraction(candidate, work/'extracted', rows, args.readobj)
        for name in PARTS:
            (candidate/name).replace(args.output/name)
    (args.output/'RC1.1_Release_Checks.json').write_text(json.dumps(report, indent=2)+'\n')
    print(f'RC1.1 archive and clean install checks passed for {len(rows)} files', flush=True)


if __name__ == '__main__':
    main()
