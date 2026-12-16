"""Assemble and verify the Windows x64 MIX candidate over the six-part Ready Edition."""

import argparse
from contextlib import ExitStack
import json
from pathlib import Path, PurePosixPath
from shutil import copyfileobj
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZipFile

from build_cache_guard import sha, verify_link
from package_full_anthology import need, windows_imports
from package_rc12_ready import copy_member
from prepare_sfz3mix import VERSION


PLAYER = 'runtime/collection/AlphaAnthology.exe'
CARD = 'runtime/collection/data/menu/sfz3mix-logo.rgba'
MANIFEST = 'READY_BUILD_MANIFEST.json'
TAG = 'v' + VERSION.replace('.', '')
CHECKS = f'Verification/MIX_{TAG}_Verification.json'
RECEIPT = f'Verification/MIX_{TAG}_Windows.build.json'
START = 'MIX_Start_Here.txt'
FIRST = f'Alpha_Anthology_RC1.2_MIX_{TAG}_Ready_Candidate_1_of_6.zip'
SOURCE = 'Corresponding_Source.txt'
REPLACED_PROOF = 'Verification/Release_Checks.json'
EXTRA = {MANIFEST, SOURCE, START, 'Start_Alpha_Anthology.cmd', 'media/PUT_YOUR_GAME_FILES_HERE.txt'}


def verified_images(proof_file, proof):
    captured = {row['file']: row for row in proof['screenshots']}
    for stage in proof['stages']:
        captured.update((row['file'], row) for row in stage['screenshots'])
    wanted = ('04-MIX-Revealed.png', '12-MIX-Training-Settings.png',
              'Stages/18/Left-16x9.png', 'Stages/18/Left-4x3.png')
    images = {}
    for name in wanted:
        path = proof_file.parent/'proof'/name
        row = captured.get(name)
        need(row and path.stat().st_size == row['bytes'] and sha(path) == row['sha256'],
             'Missing or stale MIX screenshot: ' + name)
        images[f'Verification/MIX_{TAG}/{name}'] = path
    return images


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('base', 'collection', 'card', 'proof', 'guide', 'readobj', 'work', 'output'):
        p.add_argument('--'+name, type=lambda value: Path(value).resolve(), required=True)
    a = p.parse_args(argv)
    baseline = json.loads((a.base/'Ready_Edition_Archive_Checks.json').read_text())
    proof = json.loads(a.proof.read_text())
    receipt = verify_link(a.collection)
    executable = receipt['artifact_sha256']
    need(executable == proof['windows_executable_sha256'] and proof['mix_version'] == VERSION and
         proof['development_stage_count'] == 28 and proof['gem_fighter_exact_match'] is True,
         'MIX candidate proof is incomplete or refers to another build.')
    parts = baseline['archives']
    need(len(parts) == 6, 'MIX requires all six verified Ready Edition input parts.')
    inputs = [a.base/row['name'] for row in parts]
    for path, row in zip(inputs, parts):
        need(path.stat().st_size == row['size'] and sha(path) == row['sha256'],
             'Ready Edition baseline archive differs: ' + path.name)

    a.output.mkdir(parents=True, exist_ok=True)
    a.work.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=a.work, prefix='mix-ready-') as folder, ExitStack() as stack:
        work = Path(folder)
        sources = [stack.enter_context(ZipFile(path)) for path in inputs]
        original = json.loads(sources[0].read(MANIFEST))
        need(original['source_commit'] == baseline['source_commit'], 'Ready Edition source differs.')
        rows = original['files']
        need(rows[PLAYER]['sha256'] == original['base_collection_exe_sha256'], 'Ready Edition player differs.')
        changes = {PLAYER: a.collection, CARD: a.card, CHECKS: a.proof, RECEIPT: a.collection.with_suffix('.build.json'),
                   **verified_images(a.proof, proof)}
        removed = rows.pop(REPLACED_PROOF)
        need(removed['archive'] == inputs[0].name, 'Unexpected Ready Edition verification location.')
        for name, path in changes.items():
            rows[name] = {'bytes': path.stat().st_size, 'sha256': sha(path), 'archive': inputs[0].name}
        for record in rows.values():
            if record['archive'] == inputs[0].name:
                record['archive'] = FIRST
        manifest = {
            **original,
            'source_commit': proof['source_commit'],
            'collection_exe_sha256': executable,
            'base_source_commit': baseline['source_commit'],
            'mix_version': proof['mix_version'],
            'windows_desktop_verified': proof['windows_d3d11_verified'],
        }
        candidate = work/FIRST
        with ZipFile(candidate, 'w', ZIP_DEFLATED, compresslevel=4) as bundle:
            for name in sources[0].namelist():
                if name not in {*changes, MANIFEST, SOURCE, REPLACED_PROOF}:
                    copy_member(sources[0], name, bundle, name)
            for name, path in changes.items():
                bundle.write(path, name)
            bundle.write(a.guide, START)
            bundle.writestr(SOURCE, 'https://github.com/Zer0-NexuS/alpha-anthology-recomp-redux/tree/' +
                            proof['source_commit'] + '\n')
            bundle.writestr(MANIFEST, json.dumps(manifest,indent=2)+'\n')

        install = work/'clean'
        install.mkdir()
        seen = set()
        all_parts = [candidate, *inputs[1:]]
        for path in all_parts:
            with ZipFile(path) as bundle:
                for member in bundle.infolist():
                    name = member.filename
                    relative = PurePosixPath(name)
                    need(relative.parts and not relative.is_absolute() and '..' not in relative.parts and
                         '\\' not in name and ':' not in name and relative.as_posix() == name,
                         'Unsafe MIX install path: ' + name)
                    need(name.casefold() not in seen and (name in rows or name in EXTRA),
                         'Unexpected or duplicated MIX install member: ' + name)
                    seen.add(name.casefold())
                    target = install/name
                    target.parent.mkdir(parents=True, exist_ok=True)
                    with bundle.open(member) as item, target.open('xb') as destination:
                        copyfileobj(item, destination, 1024*1024)
                    if name in rows:
                        row = rows[name]
                        need(path.name == row['archive'] and target.stat().st_size == row['bytes'] and
                             sha(target) == row['sha256'], 'MIX install bytes differ: ' + name)
        need(seen == {name.casefold() for name in rows.keys() | EXTRA}, 'Missing MIX install files.')
        for name in (PLAYER, 'AlphaAnthologyDisc.exe'):
            windows_imports(install/name, a.readobj, gui=True)
        result = {
            'mix_version': proof['mix_version'],
            'source_commit': proof['source_commit'],
            'windows_executable_sha256': executable,
            'installed_files': len(seen),
            'windows_d3d11_verified': proof['windows_d3d11_verified'],
            'archives': [dict(name=path.name, size=path.stat().st_size, sha256=sha(path)) for path in all_parts],
        }
        report_name = f'MIX_{TAG}_Ready_Archive_Checks.json'
        with TemporaryDirectory(dir=a.output, prefix='mix-output-') as staging:
            staged = Path(staging)
            with candidate.open('rb') as original_file, (staged/FIRST).open('xb') as destination:
                copyfileobj(original_file, destination, 1024*1024)
            need(sha(staged/FIRST) == result['archives'][0]['sha256'], 'Saved MIX candidate archive differs.')
            (staged/report_name).write_text(json.dumps(result,indent=2)+'\n')
            (staged/FIRST).replace(a.output/FIRST)
            (staged/report_name).replace(a.output/report_name)
    print(f'Clean MIX installation verified {len(seen)} files from all six parts.',flush=True)


if __name__ == '__main__':
    main()
