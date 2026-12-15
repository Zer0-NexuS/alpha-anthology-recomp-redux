"""Assemble the private RC 1.2 developer installation from verified RC1.1 inputs."""

import argparse
from hashlib import file_digest
from itertools import chain
import json
from pathlib import Path, PurePosixPath
from shutil import copyfileobj
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

from build_cache_guard import sha, verify_link
from package_full_anthology import (
    GENERATED, MENU_MUSIC_SHA256, RC1_BEZEL, RC1_BEZEL_SHA256, ROOT,
    check_carousel, check_install, need,
)

CHUNK_BUDGET = 89 * 1024 * 1024
BUILD_TIME = (2026, 12, 14, 0, 0, 0)


def member_info(name):
    info = ZipInfo(name, BUILD_TIME)
    info.compress_type = ZIP_DEFLATED
    info.external_attr = 0o100644 << 16
    return info


def write_path(archive, path, name):
    with path.open('rb') as source, archive.open(member_info(name), 'w') as destination:
        copyfileobj(source, destination, 1024 * 1024)


def checked_install(baseline, inputs, destination):
    """Validate and materialize exactly the baseline files listed by the manifest."""
    expected = inputs['developer_baseline']
    paths = [baseline / name for name in expected]
    for path in paths:
        need(sha(path) == expected[path.name], 'Developer rollback archive differs: ' + path.name)
    with ZipFile(paths[0]) as archive:
        manifest = json.loads(archive.read('BUILD_MANIFEST.json'))
    rows = {row['path']: row for row in manifest['files']}
    need(len(rows) == len(manifest['files']) and len({name.casefold() for name in rows}) == len(rows),
         'Developer rollback contains duplicate paths')
    weights = {}
    for path in paths:
        with ZipFile(path) as archive:
            names = archive.namelist()
            need(len(names) == len(set(names)), 'Duplicate member in ' + path.name)
            for member in archive.infolist():
                name = member.filename
                if name in GENERATED:
                    continue
                rel = PurePosixPath(name)
                need(rel.parts and not rel.is_absolute() and '..' not in rel.parts and
                     '\\' not in name and ':' not in name and rel.as_posix() == name,
                     'Unsafe developer rollback path: ' + name)
                want = rows[name]
                need(want['archive'] == path.name and want['bytes'] == member.file_size,
                     'Wrong developer rollback member: ' + name)
                target = destination/name
                target.parent.mkdir(parents=True, exist_ok=True)
                with archive.open(member) as source, target.open('xb') as output:
                    copyfileobj(source, output, 1024 * 1024)
                need(sha(target) == want['sha256'], 'Wrong developer rollback contents: ' + name)
                weights[name] = member.compress_size + 256
    need(weights.keys() == rows.keys(), 'Incomplete developer rollback inventory')
    return rows, weights, manifest


def distribute(rows, weights):
    groups = [[]]
    weight = 0
    for name in sorted(rows, key=lambda name: (name != 'AlphaAnthology.exe', name)):
        size = weights[name]
        if groups[-1] and weight + size > CHUNK_BUDGET:
            groups.append([])
            weight = 0
        groups[-1].append(rows[name])
        weight += size
    archives = [f'Alpha_Anthology_RC1.2_Developer_Windows_x64_{i}_of_{len(groups)}.zip'
                for i in range(1, len(groups) + 1)]
    for filename, group in zip(archives, groups):
        for row in group:
            row['archive'] = filename
    return archives, groups


def verify_extraction(folder, destination, archives, groups, readobj):
    for index, (filename, group) in enumerate(zip(archives, groups)):
        expected = {row['path'] for row in group}
        if index == 0:
            expected |= GENERATED
        with ZipFile(folder/filename) as archive:
            members = archive.namelist()
            need(len(members) == len(set(members)) and set(members) == expected,
                 'Developer package inventory differs: ' + filename)
            archive.extractall(destination)
        print('Extracted ' + filename, flush=True)
    for row in chain.from_iterable(groups):
        path = destination/row['path']
        with path.open('rb') as stream:
            need(path.stat().st_size == row['bytes'] and file_digest(stream, 'sha256').hexdigest() == row['sha256'],
                 'Developer install member differs: ' + row['path'])
    check_install(destination, readobj, no_hyper_audio=True, no_music=True)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ('baseline', 'collection', 'repeat', 'work', 'output', 'readobj',
                'proof', 'sdk', 'sodium', 'menu-music'):
        parser.add_argument('--'+key, type=lambda value: Path(value).resolve(), required=True)
    args = parser.parse_args(argv)
    inputs = json.loads((ROOT/'BUILD_INPUTS_RC1_2.json').read_text())
    collection_digest = inputs['developer_collection_sha256']
    for build in (args.collection, args.repeat):
        need(verify_link(build)['artifact_sha256'] == collection_digest, 'Incorrect RC 1.2 collection rebuild')
    proof = json.loads(args.proof.read_text())
    need(proof['developer_collection_sha256'] == collection_digest and
         proof['gem_fighter']['validated_stage_count'] == 8 and
         proof['gem_fighter']['matching_intro_fields'] > 200 and
         proof['hyper_max']['life_bar_gradients'] is True and proof['hyper_max']['power_meter_gradients'] is True,
         'RC 1.2 evidence is incomplete or identifies a different executable')
    need(sha(args.menu_music) == MENU_MUSIC_SHA256, 'Reference menu music differs')
    args.output.mkdir(parents=True, exist_ok=True)
    args.work.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=args.work, prefix='rc12-developer-') as folder:
        work = Path(folder)
        install = work/'input'
        rows, weights, baseline_manifest = checked_install(args.baseline, inputs, install)
        print(f'Verified {len(rows)} files from the RC1.1 HUD rollback', flush=True)
        player = install/'AlphaAnthology.exe'
        player.unlink()
        player.symlink_to(args.collection)
        rows[player.name].update(bytes=player.stat().st_size, sha256=collection_digest)
        need(sha(install/RC1_BEZEL) == RC1_BEZEL_SHA256, 'Developer build bezel differs')
        report = check_install(install, args.readobj, no_hyper_audio=True, no_music=True)
        report.update(check_carousel(install, work, args.sdk, args.sodium, args.menu_music))
        report.update(evidence=proof, inherited_baseline_executables={
            name: row['sha256'] for name, row in rows.items()
            if name != player.name and '/' not in name and name.casefold().endswith(('.exe', '.dll'))
        }, windows_desktop_execution=False, clean_extraction_verified=True)
        archives, groups = distribute(rows, weights)
        manifest = dict(build='Street Fighter Alpha Anthology (RC 1.2)', release='RC1.2',
                        target='Windows 10/11 x64', archives=archives, files=list(chain.from_iterable(groups)),
                        verification=report, original_media_required_for=baseline_manifest['original_media_required_for'])
        with TemporaryDirectory(dir=args.output, prefix='rc12-archive-') as staging:
            candidate = Path(staging)
            for index, (filename, group) in enumerate(zip(archives, groups)):
                with ZipFile(candidate/filename, 'w', ZIP_DEFLATED, compresslevel=4) as archive:
                    for row in group:
                        write_path(archive, install/row['path'], row['path'])
                    if index == 0:
                        write_path(archive, ROOT/'docs/RC1_2_DEVELOPER_SETUP.md', 'README.md')
                        archive.writestr(member_info('BUILD_MANIFEST.json'), json.dumps(manifest, indent=2)+'\n')
                        archive.writestr(member_info('Verification/Release_Checks.json'), json.dumps(report, indent=2)+'\n')
            verify_extraction(candidate, work/'clean-install', archives, groups, args.readobj)
            for filename in archives:
                path = candidate/filename
                print(f'{sha(path)}  {path.stat().st_size}  {filename}', flush=True)
                path.replace(args.output/filename)
    print(f'Developer clean extraction verified {len(rows)} files across {len(archives)} archives', flush=True)


if __name__ == '__main__':
    main()
