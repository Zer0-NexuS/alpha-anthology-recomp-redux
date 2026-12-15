"""Package the asset-free Windows Disc Edition after verification."""

import argparse
import json
from pathlib import Path, PurePosixPath
import re
from shutil import copyfileobj
import subprocess
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

from build_cache_guard import sha, verify_link
from package_full_anthology import ROOT, need, windows_imports
from package_full_anthology import SYSTEM_DLLS
from prepare_handheld_runtime import pe_imports


def archive_info(name):
    info = ZipInfo(name, (2026, 12, 14, 0, 0, 0))
    info.compress_type = ZIP_DEFLATED
    info.external_attr = 0o100644 << 16
    return info


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ('ui', 'saturn', 'source', 'handheld', 'readobj', 'nm', 'proof', 'output'):
        parser.add_argument('--'+key, type=lambda value: Path(value).resolve(), required=True)
    parser.add_argument('--setup', type=Path, default=ROOT/'docs/RC1_1_DISC_EDITION_SETUP.txt')
    parser.add_argument('--reproducible', action='store_true', help='Use stable ZIP metadata for RC 1.2')
    args = parser.parse_args(argv)
    players = {
        'AlphaAnthologyDisc.exe': args.ui,
        'AlphaSaturn.exe': args.saturn,
    }
    receipts = {name: verify_link(path)['artifact_sha256'] for name, path in players.items()}
    proof = json.loads(args.proof.read_text())
    need(proof['windows_executables'] == receipts, 'Verification identifies another build.')
    need(proof['source_archive_sha256'] == sha(args.source), 'Verification identifies another source archive.')
    need(proof['ps2_chd']['passed'] and proof['ps2_chd']['verified_modules'] == 9 and
         proof['saturn_disc']['boot_to_battle'] and proof['wrong_media_rejected'] and
         proof['compiled_saturn_shaders_passed'], 'Disc import or Saturn acceptance is incomplete.')

    symbols = subprocess.check_output([str(args.nm), '--defined-only', '--just-symbol-name', str(args.saturn)], text=True)
    need(not re.search(r'^alpha_(?:i_|sound_(?:compiled_|[0-9a-f]{6}_))', symbols, re.MULTILINE),
         'Disc Edition must load game code from the player’s media.')
    need('disc_open' in symbols and 'm68k_run' in symbols, 'Saturn direct disc or sound runtime is missing.')
    with ZipFile(args.source) as archive:
        names = archive.namelist()
        for name in names:
            path = PurePosixPath(name)
            need(not path.is_absolute() and '..' not in path.parts and '\\' not in name and ':' not in name,
                 'Unsafe corresponding-source path.')
            need(path.suffix.casefold() not in {'.exe','.dll','.iso','.chd','.rom','.gba','.gbc','.sfc','.mp3','.apatch'},
                 'Game or runtime payload in corresponding source.')
        need(len(names) == len(set(names)) and archive.testzip() is None, 'Invalid source archive.')
        need(any(name.endswith('/src/disc_edition/media.cpp') for name in names) and
             any(name.endswith('/src/disc_edition/launcher.cpp') for name in names),
             'The importer or launcher source is missing.')

    payload = {
        **players,
        'SDL3.dll': args.saturn.parent/'SDL3.dll',
        'README.txt': args.setup,
        'credit.md': ROOT/'credit.md',
        'DISCLAIMER.md': ROOT/'DISCLAIMER.md',
        'Corresponding_Source.zip': args.source,
        'Verification/Release_Checks.json': args.proof,
        'Licenses/Mednafen-COPYING.txt': ROOT/'licenses/Mednafen_COPYING.txt',
        'Licenses/libchdr-LICENSE.txt': ROOT/'third_party/libchdr/LICENSE.txt',
        'Licenses/RecompHostKit-LICENSE.txt': ROOT/'third_party/RecompHostKit/LICENSE',
    }
    runtime = args.handheld/'data/handheld/retroarch'
    handheld_members = {p.relative_to(runtime).as_posix(): p for p in runtime.rglob('*') if p.is_file()}
    need(set(handheld_members) == set(proof['retroarch']['runtime_files']), 'RetroArch runtime inventory differs.')
    for name, path in handheld_members.items():
        part = PurePosixPath(name)
        allowed = part.suffix.casefold() in {'.exe','.dll','.png','.info','.txt','.cfg','.filt','.glsl','.glslp'}
        need(allowed and not path.is_symlink() and sha(path) == proof['retroarch']['runtime_files'][name],
             'Unexpected or altered RetroArch runtime member: '+name)
        payload['data/handheld/retroarch/'+name] = path
    for needed in ('retroarch.exe', 'cores/gambatte_libretro.dll', 'cores/mgba_libretro.dll',
                   'cores/snes9x_libretro.dll', 'overlays/gbc.png', 'overlays/gba.png',
                   'overlays/snes.png', 'shaders/handheld/lcd3x.glslp', 'filters/video/Normal2x.filt'):
        need(needed in handheld_members, 'Missing ready-to-play RetroArch component: '+needed)
    dlls = {p.name.casefold() for p in runtime.glob('*.dll')}
    for name, path in handheld_members.items():
        if path.suffix.lower() not in {'.dll', '.exe'}:
            continue
        absent = {n for n in pe_imports(path) if n.casefold() not in dlls and
                  n.casefold().removesuffix('.dll') not in SYSTEM_DLLS and
                  not n.casefold().startswith(('api-ms-win-', 'ext-ms-win-'))}
        need(not absent, 'Missing RetroArch Windows DLLs for '+name+': '+', '.join(sorted(absent)))
    instructions = {
        'media/PUT_YOUR_GAME_FILES_HERE.txt': 'The supported revisions and filenames are in README.txt.\n',
        'data/gbc-alpha/DROP_GAME_HERE.txt': 'Game Boy Color. Place the supported cartridge dump here as game.gbc.\n',
        'data/gba-alpha3/DROP_GAME_HERE.txt': 'Game Boy Advance. Place the supported cartridge dump here as game.gba.\n',
        'data/snes-alpha2/DROP_GAME_HERE.txt': 'Super Nintendo. Place the supported headerless cartridge dump here as game.sfc.\n',
    }
    manifest = {name: {'bytes': path.stat().st_size, 'sha256': sha(path)} for name, path in payload.items()}
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=args.output.parent, prefix='disc-edition-check-') as work:
        work = Path(work)
        candidate = work/args.output.name
        with ZipFile(candidate, 'w', ZIP_DEFLATED, compresslevel=4) as archive:
            for name, path in payload.items():
                if args.reproducible:
                    with path.open('rb') as source, archive.open(archive_info(name), 'w') as destination:
                        copyfileobj(source, destination, 1024 * 1024)
                else:
                    archive.write(path, name)
            contents = {'BUILD_MANIFEST.json': json.dumps(manifest, indent=2)+'\n', **instructions}
            for name, text in contents.items():
                archive.writestr(archive_info(name) if args.reproducible else name, text)
        install = work/'clean-install'
        with ZipFile(candidate) as archive:
            names = archive.namelist()
            need(len(names) == len(set(names)) and archive.testzip() is None, 'Invalid Disc Edition ZIP.')
            need(set(names) == set(payload) | {'BUILD_MANIFEST.json'} | set(instructions),
                 'Unexpected content in Disc Edition.')
            archive.extractall(install)
        for name, expected in manifest.items():
            need(sha(install/name) == expected['sha256'], 'Installed file differs: '+name)
        for player in players:
            windows_imports(install/player, args.readobj, gui=True)
        windows_imports(install/'SDL3.dll', args.readobj)
        need(not (install/'cache').exists() and
             not any(p.suffix.casefold() in {'.chd','.iso','.gba','.gbc','.sfc','.rom','.bin','.mp3','.apatch'}
                     for p in (install/'data').rglob('*') if p.is_file()),
             'The clean installation cannot include original media or a private asset cache.')
        candidate.replace(args.output)
    print(f'Disc Edition clean install and package checks passed. SHA-256 {sha(args.output)}', flush=True)


if __name__ == '__main__':
    main()
