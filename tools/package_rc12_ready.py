"""Assemble the RC 1.2 Ready-to-Play candidate from the verified developer build."""
import argparse
from contextlib import ExitStack
from hashlib import file_digest
import json
from pathlib import Path, PurePosixPath
from shutil import copyfileobj
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZipFile

from build_cache_guard import sha, verify_link
from package_full_anthology import ROOT, need, windows_imports

OFFLINE = {'alpha','alpha2','zero2alpha','alpha2gold','alpha3','upper','hyper','hyper-max','gemfighter','menu','filters'}
PLAYERS = {'AlphaMax.exe', 'AlphaDreamcast.exe', 'AlphaNaomi.exe', 'AlphaPublicity.exe', 'AlphaSaturn.exe'}
MEDIA_FILES = {'data/gbc-alpha/game.gbc', 'data/gba-alpha3/game.gba', 'data/snes-alpha2/game.sfc', 'data/publicity/sfzch.zip'}


def digest(archive, name):
    with archive.open(name) as stream:
        return file_digest(stream, 'sha256').hexdigest()


def installed_paths(name):
    if name in MEDIA_FILES:
        return []
    if name == 'AlphaAnthology.exe':
        return ['runtime/collection/' + name]
    if name == 'SDL3.dll':
        return ['runtime/' + name, 'runtime/collection/' + name]
    if name in PLAYERS:
        return ['runtime/' + name]
    if name.startswith('data/'):
        prefix = 'runtime/collection/' if PurePosixPath(name).parts[1] in OFFLINE else 'runtime/'
        return [prefix + name]
    if name.startswith(('licenses/', 'Verification/')) or name in {'credit.md', 'DISCLAIMER.md'}:
        return [name]
    return []


def copy_member(source, name, target, new_name):
    with source.open(name) as original, target.open(new_name, 'w') as output:
        copyfileobj(original, output, 1024 * 1024)


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__)
    for arg in ('ui', 'input-parts', 'baseline', 'verification', 'readobj', 'output'):
        p.add_argument('--' + arg, required=True, type=lambda value: Path(value).resolve())
    p.add_argument('--source-commit', required=True)
    a = p.parse_args(argv)
    receipt = verify_link(a.ui)
    proof = json.loads(a.verification.read_text())
    need('READY-TO-PLAY EDITION'.encode('utf-16le') in a.ui.read_bytes(), 'The launcher is missing the Ready-to-Play mode.')
    need(proof['cases'] and all('accepted' in case for case in proof['cases']), 'Missing media verification.')
    baseline = json.loads(a.baseline.read_text())
    parts = baseline['full_build_parts']
    need(len(parts) == 6, 'Expected six pinned input parts.')
    names = [f'Alpha_Anthology_RC1.2_Ready_Windows_x64_{i}_of_6.zip' for i in range(1, 7)]
    a.output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=a.output, prefix='ready-check-') as temp, ExitStack() as stack:
        work = Path(temp)
        sources = []
        for part in parts:
            path = a.input_parts/part['name']
            need(path.stat().st_size == part['size'] and sha(path) == part['sha256'], 'Developer input archive differs: ' + path.name)
            sources.append(stack.enter_context(ZipFile(path)))
        original = json.loads(sources[0].read('BUILD_MANIFEST.json'))
        need(original['verification']['exe_sha256'] == baseline['exe_sha256'], 'Developer executable identity differs.')
        expected = {r['path']:r for r in original['files']}
        members = {}
        for i,archive in enumerate(sources):
            for name in archive.namelist():
                path = PurePosixPath(name)
                need(not path.is_absolute() and '..' not in path.parts and '\\' not in name and ':' not in name, 'Unsafe input path.')
                need(name not in members, 'Duplicate developer input: ' + name)
                members[name] = (i,archive)
        need(set(members) - {'BUILD_MANIFEST.json','Verification/Release_Checks.json','README.md','Start_Alpha_Anthology.cmd'} <= set(expected),
             'Unexpected carry-forward files.')
        need(set(expected) <= set(members), 'Developer runtime inventory differs.')
        file_map = {}
        for name, (index, source) in members.items():
            for dest in installed_paths(name):
                file_map[dest] = (index, source, name)
        need({f'runtime/{name}' for name in PLAYERS} <= set(file_map), 'The native player set is incomplete.')
        need(not any(PurePosixPath(n).suffix.casefold() in {'.iso','.chd','.gdi','.cue','.gba','.gbc','.sfc'} for n in file_map),
             'An owner game image was present in the portable package.')
        add = {
            'AlphaAnthologyDisc.exe':a.ui,
            'Verification/Media_Verification.json':a.verification,
            'README.txt':ROOT/'docs/RC1_2_READY_EDITION.md',
            'licenses/libchdr-LICENSE.txt':ROOT/'third_party/libchdr/LICENSE.txt',
        }
        text = {
            'media/PUT_YOUR_GAME_FILES_HERE.txt':'Open the launcher, select a title, then choose Scan Media Folder.\n',
            'Start_Alpha_Anthology.cmd':'@echo off\r\nstart "" "%~dp0AlphaAnthologyDisc.exe"\r\n',
            'Corresponding_Source.txt':f'https://github.com/Zer0-NexuS/alpha-anthology-recomp-redux/tree/{a.source_commit}\n',
        }
        manifest = {}
        for dest, (index, source, name) in file_map.items():
            info = source.getinfo(name)
            row = expected.get(name)
            checksum = digest(source,name)
            need(row is None or (checksum == row['sha256'] and info.file_size == row['bytes'] and row['archive'] == parts[index]['name']),
                 'Stale package member: ' + name)
            manifest[dest] = dict(bytes=info.file_size, sha256=checksum, archive=names[index])
        for name,path in add.items():
            manifest[name] = dict(bytes=path.stat().st_size, sha256=sha(path), archive=names[0])
        need(manifest['AlphaAnthologyDisc.exe']['sha256'] == receipt['artifact_sha256'], 'Launcher differs from its verified link.')
        planned = [*manifest,*text]
        need(len(planned) == len({n.casefold() for n in planned}), 'Duplicate installed paths.')
        for index,name in enumerate(names):
            with ZipFile(work/name, 'w', ZIP_DEFLATED, compresslevel=4) as target:
                for dest,(owner,source,member) in file_map.items():
                    if index == owner:
                        copy_member(source,member,target,dest)
                if index == 0:
                    for dest,path in add.items():
                        target.write(path,dest)
                    for dest,contents in text.items():
                        target.writestr(dest,contents)
                    target.writestr('READY_BUILD_MANIFEST.json',json.dumps({
                        'source_commit':a.source_commit, 'base_collection_exe_sha256':baseline['exe_sha256'],
                        'launcher_sha256':receipt['artifact_sha256'], 'windows_desktop_verified':False,
                        'files':manifest,
                    },indent=2)+'\n')
        install = work/'clean'
        seen = set()
        for name in names:
            with ZipFile(work/name) as archive:
                need(archive.testzip() is None, 'Archive CRC check failed.')
                for member in archive.namelist():
                    need(member not in seen, 'Duplicate ready install member.')
                    seen.add(member)
                    archive.extract(member,install)
        need(seen == set(manifest)|set(text)|{'READY_BUILD_MANIFEST.json'}, 'Ready package inventory mismatch.')
        for name, row in manifest.items():
            path = install/name
            need(path.stat().st_size == row['bytes'] and sha(path) == row['sha256'], 'Installed file differs: ' + name)
        for name in ['AlphaAnthologyDisc.exe','runtime/collection/AlphaAnthology.exe',
                     *('runtime/'+name for name in PLAYERS),'runtime/data/handheld/retroarch/retroarch.exe']:
            windows_imports(install/name,a.readobj,gui=True)
        ready = [dict(name=n, size=(work/n).stat().st_size, sha256=sha(work/n)) for n in names]
        for name in names:
            (work/name).replace(a.output/name)
        (a.output/'Ready_Edition_Archive_Checks.json').write_text(json.dumps({
            'source_commit':a.source_commit,'archives':ready,'installed_files':len(seen),'windows_desktop_verified':False,
        },indent=2)+'\n')
    print('Verified six ready-to-play archives, launcher, players, and clean installation.',flush=True)


if __name__ == '__main__':
    main()
