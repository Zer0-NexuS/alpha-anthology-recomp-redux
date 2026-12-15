"""Cumulative Windows beta patch; changed bytes require content-bound receipts."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import zipfile
from package_beta_patch import forbidden
from build_cache_guard import verify_link

ROOT = Path(__file__).resolve().parents[1]


def digest(data):
    return hashlib.sha256(data).hexdigest()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--parent', type=Path, required=True)
    a = p.parse_args()
    assert digest(a.parent.read_bytes()) == '95c7ac4d355c4d0c62d730ccc94d2072b93c769ee39bc062ea083457d50d2a83'
    subprocess.run(['python3', str(ROOT / 'tools/verify_max18.py')], check=True)
    with zipfile.ZipFile(a.parent) as z:
        assert z.testzip() is None
        payload = {n: z.read(n) for n in z.namelist() if n not in {'BUILD_MANIFEST.json', 'PATCH_MANIFEST.json'}}
        build = json.loads(z.read('BUILD_MANIFEST.json'))
        patch = json.loads(z.read('PATCH_MANIFEST.json'))
        for r in patch['files']:
            assert digest(payload[r['path']]) == r['sha256']
    unchanged = {n: digest(payload[n]) for n in ['AlphaNaomi.exe', 'AlphaDreamcast.exe', 'AlphaSaturn.exe', 'AlphaPublicity.exe']}
    for name, folder in [('AlphaMax.exe', 'max_windows'), ('AlphaAnthology.exe', 'collection_windows')]:
        binary = ROOT / 'build' / folder / name
        verify_link(binary)
        payload[name] = binary.read_bytes()
    payload['READ_ME_BETA_02_PATCH_18.txt'] = (ROOT / 'docs/READ_ME_BETA_02_PATCH_18.txt').read_bytes()
    for f in sorted((ROOT / 'evidence/max18').glob('*')):
        if f.is_file():
            payload['Verification/MAX_18/' + f.name] = f.read_bytes()
    assert all(not forbidden(n) for n in payload)
    assert all(digest(payload[n]) == sha for n, sha in unchanged.items())
    assert not any(Path(n).suffix.lower() in {'.mp3', '.opus', '.flac', '.ogg', '.vmu', '.vms', '.vmi', '.dci'} for n in payload)
    versions = dict(build['component_versions'])
    versions.update({'AlphaMax.exe': 'Beta 02 Patch 18', 'AlphaAnthology.exe': 'Beta 02 Patch 18'})
    for name, label in versions.items():
        assert label.encode() in payload[name]
    baseline = {r['path']: r for r in build['files']}
    previous = {r['path']: r for r in patch['files']}
    rows = []
    for name, data in sorted(payload.items()):
        row = dict(path=name, bytes=len(data), sha256=digest(data))
        baseline[name] = row
        rows.append(dict(row, previous_sha256=previous.get(name, {}).get('previous_sha256')))
    build.update(build='Alpha Anthology Beta 02 Patch 18', fresh_build=False,
                 release_type='cumulative Windows beta patch — MAX corner motion and build safeguards',
                 component_versions=versions, files=[baseline[n] for n in sorted(baseline)],
                 changed_executable_build_receipts_verified=True, windows_execution_verified=False)
    patch.update(build=build['build'], files=rows, component_versions=versions,
                 max_evidence='Verification/MAX_18', windows_execution_verified=False)
    output = ROOT.parent / 'Alpha_Anthology_Beta_02_Patch_18_Windows_x64.zip'
    pending = output.with_suffix('.partial.zip')
    with zipfile.ZipFile(pending, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for name, data in sorted(payload.items()):
            z.writestr(name, data)
        z.writestr('BUILD_MANIFEST.json', json.dumps(build, indent=2) + '\n')
        z.writestr('PATCH_MANIFEST.json', json.dumps(patch, indent=2) + '\n')
    with zipfile.ZipFile(pending) as z:
        assert z.testzip() is None and len(z.namelist()) == len(set(z.namelist()))
        for row in rows:
            assert digest(z.read(row['path'])) == row['sha256']
    pending.replace(output)
    report = dict(passed=True, path=str(output), bytes=output.stat().st_size,
                  sha256=digest(output.read_bytes()), cumulative_over_patch17=True,
                  component_versions=versions, unchanged_other_players=True,
                  changed_executables_have_content_bound_receipts=True,
                  game_payloads=0, hyper_audio_payloads=0, save_payloads=0)
    (ROOT / 'evidence/beta02_patch18_package.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
