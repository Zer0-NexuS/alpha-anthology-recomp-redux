"""Package the complete RC 1.2.3 developer installation and verify its extraction."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime
import json
import os
from pathlib import Path
from shutil import copyfileobj
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile
from zoneinfo import ZoneInfo

from package_full_anthology import check_install, need
from verify_release_inventory import checked_paths, sha, verify_install, verify_players
from verify_release_visuals import verify_labels, verify_visuals
from collection_launcher import verify_launcher

PREFIX = 'Alpha_Anthology_RC1.2.3_Full_Developer_Windows_x64'
REPLACED = {'AlphaAnthology.exe', 'AlphaPublicity.exe', 'AlphaSaturn.exe', 'AlphaMax.exe',
            'README.md', 'Start_Alpha_Anthology.cmd'}
STORED = {'.aop', '.at3', '.jpg', '.jpeg', '.mp3', '.part', '.png', '.zip', '.mp4'}


def evidence_group(groups, remaining, weight):
    need(0 < weight <= 103_000_000, 'Split the oversized verification clip before packaging')
    group = next((key for key in reversed(groups) if remaining[key] >= weight), None)
    if group is None:
        index = 1
        while f'{PREFIX}_Verification_{index:02d}.zip' in groups:
            index += 1
        group = f'{PREFIX}_Verification_{index:02d}.zip'
        groups[group] = []
        remaining[group] = 103_000_000
    remaining[group] -= weight
    return group


def baseline_name(name):
    if name.startswith('Verification/'):
        return 'Verification/Baseline_RC1.2/' + name.removeprefix('Verification/')
    return name


def write_archive(path, rows, install):
    with ZipFile(path, 'x', ZIP_DEFLATED, compresslevel=3) as archive:
        for row in rows:
            source = install/row['path']
            method = ZIP_STORED if source.suffix.lower() in STORED else ZIP_DEFLATED
            archive.write(source, row['path'], compress_type=method)
    return {'filename': path.name, 'bytes': path.stat().st_size, 'sha256': sha(path)}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('install', 'baseline-manifest', 'verification', 'source', 'readobj', 'output'):
        parser.add_argument('--'+name, type=Path, required=True)
    parser.add_argument('--source-commit', required=True)
    parser.add_argument('--source-tree', required=True)
    args = parser.parse_args(argv)
    install = args.install.resolve()
    baseline = json.loads(args.baseline_manifest.read_text())
    old = checked_paths(baseline['files'])
    contract = verify_players(install)
    need(contract['version'].startswith('RC 1.2.3'),
         'The RC 1.2.3 packager requires its matching source checkout and player contract')
    proof = json.loads(args.verification.read_text())
    # Inventory and native-host checks alone never authorize a Windows release.
    # This includes unchanged carried-forward components and both aspect modes.
    target_visuals = verify_visuals(install, proof, args.verification, args.source_tree)
    verify_labels(install)
    verify_launcher((install/'Start_Alpha_Anthology.cmd').read_bytes(), contract['players'])
    need(proof.get('corresponding_source_sha256') == sha(args.source),
         'The verified source archive differs from the source being packaged')
    need(proof['players'] == contract['players'], 'Regression proof identifies another player set')
    required = {'alpha3_super_finish', 'mix_title_attract', 'publicity_super_finish', 'saturn_meter_restore'}
    need(set(proof['checks']) >= required and all(proof['checks'][key]['passed'] for key in required),
         'A reported RC 1.2.3 regression remains open')
    expected = {}
    for name, row in old.items():
        current = baseline_name(name)
        path = install/current
        need(path.is_file() and not path.is_symlink(), 'Missing current file ' + current)
        if name not in REPLACED:
            need(path.stat().st_size == row['bytes'] and sha(path) == row['sha256'],
                 'Carried-forward baseline file changed ' + current)
        expected[current] = row
    media = {row['path'] for row in baseline['assembled_media']}
    for row in baseline['assembled_media']:
        path = install/row['path']
        need(path.stat().st_size == row['bytes'] and sha(path) == row['sha256'],
             'Original assembled media changed ' + row['path'])
    paths = sorted(path for path in install.rglob('*') if path.is_file())
    for path in paths:
        name = path.relative_to(install).as_posix()
        need(name in expected or name in media or name.startswith('Verification/RC1.2.3/'),
             'Unlisted material in release staging ' + name)
        need(not path.is_symlink(), 'Unexpected release symlink ' + name)
    install_checks = check_install(install, args.readobj)
    groups = {row['filename']: [] for row in baseline['archives']}
    remaining = {row['filename']: 103_000_000-row['bytes'] for row in baseline['archives']}
    for path in paths:
        name = path.relative_to(install).as_posix()
        if name in media:
            continue
        if name in expected:
            archive = expected[name]['archive']
        else:
            weight = path.stat().st_size + 256
            archive = evidence_group(groups, remaining, weight)
        groups[archive].append({'path': name, 'bytes': path.stat().st_size, 'sha256': sha(path)})
    checked_paths([row for rows in groups.values() for row in rows])
    args.output.mkdir(parents=True, exist_ok=True)
    need(not list(args.output.iterdir()), 'Use an empty RC 1.2.3 output directory')
    old_archives = {row['filename']: row for row in baseline['archives']}

    def package_group(item):
        name, rows = item
        target = args.output/name.replace('Alpha_Anthology_RC1.2_MIX_v032_Full_Developer_Windows_x64', PREFIX)
        original = args.baseline_manifest.parent/name
        original_rows = {row['path']: (row['bytes'], row['sha256'])
                         for row in baseline['files'] if row['archive'] == name}
        current_rows = {row['path']: (row['bytes'], row['sha256']) for row in rows}
        if current_rows == original_rows:
            need(sha(original) == old_archives[name]['sha256'], 'Rollback archive changed ' + name)
            os.link(original, target)
            result = {'filename': target.name, 'bytes': target.stat().st_size, 'sha256': sha(target)}
        else:
            result = write_archive(target, rows, install)
        need(result['bytes'] < 104_857_600, 'Split oversized archive before uploading ' + target.name)
        for row in rows:
            row['archive'] = target.name
        print('Packaged ' + target.name, flush=True)
        return result

    with ThreadPoolExecutor(max_workers=3) as pool:
        archives = list(pool.map(package_group, groups.items()))
    manifest = {'product': 'Alpha Anthology RC 1.2.3 Full Developer Windows x64',
                'version': contract['version'], 'timestamp': datetime.now(ZoneInfo('America/Los_Angeles')).isoformat(),
                'git_commit': args.source_commit, 'git_tree': args.source_tree,
                'corresponding_source_sha256': sha(args.source),
                'collection_executable_sha256': contract['players']['AlphaAnthology.exe'],
                'archives': archives, 'files': sorted([row for rows in groups.values() for row in rows], key=lambda row: row['path']),
                'assembled_media': baseline['assembled_media'], 'original_media_required_from_user': [],
                'verification': {'install_checks': install_checks, 'regressions': proof,
                                 'baseline_files_preserved_by_content': len(old)-len(REPLACED),
                                 'windows_direct3d_playthrough': 'passed',
                                 'target_visuals': target_visuals}}
    manifest_path = args.output/(PREFIX+'_Manifest.json')
    manifest_path.write_text(json.dumps(manifest, indent=2)+'\n')
    clean = args.output.parent/'clean-install'
    clean.mkdir()
    seen = set()
    for row in archives:
        with ZipFile(args.output/row['filename']) as archive:
            for entry in archive.infolist():
                need(not entry.is_dir() and entry.filename.casefold() not in seen,
                     'Duplicate installed path in ' + row['filename'])
                seen.add(entry.filename.casefold())
            archive.extractall(clean)
    for row in manifest['assembled_media']:
        destination = clean/row['path']
        destination.parent.mkdir(parents=True, exist_ok=True)
        with destination.open('xb') as output:
            for name in row['parts']:
                with (clean/name).open('rb') as part:
                    copyfileobj(part, output, 4*1024*1024)
    count = verify_install(clean, manifest_path)
    check_install(clean, args.readobj)
    manifest['verification'].update(clean_extraction_verified=True, installed_files_verified=count,
                                    zero_extra_installed_files=True, zero_stale_file_digests=True)
    manifest_path.write_text(json.dumps(manifest, indent=2)+'\n')
    print(f'RC 1.2.3 clean extraction verified {count} files across {len(archives)} archives', flush=True)


if __name__ == '__main__':
    main()
