"""Package the owner-requested current Windows test, retaining Patch19 rollback."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import zipfile
from build_cache_guard import sha, verify_link
from package_beta_patch import forbidden

ROOT = Path(__file__).resolve().parents[1]
PARENT_SHA = 'ca5dd90e0d459a344a32cf8d00829204ef88f0d5553b861bd722c6efb5ba3634'


def digest(data):
    return hashlib.sha256(data).hexdigest()


def main():
    parent = ROOT.parent / 'recovery/Alpha_Anthology_Beta_02_Patch_19_Windows_x64.zip'
    assert sha(parent) == PARENT_SHA
    for script in ['precompile_max_shaders.py', 'precompile_saturn_shaders.py']:
        subprocess.run(['python3', str(ROOT / 'tools' / script), '--check'], check=True)
    subprocess.run(['python3', str(ROOT / 'tools/check_publicity_shader_bindings.py'),
                    '--binary', str(ROOT / 'build/publicity_windows/AlphaPublicity.exe')], check=True)
    for row in json.loads((ROOT / 'evidence/max18/Accepted_Patch17_Protection.json').read_text())['files']:
        assert sha(ROOT / row['path']) == row['sha256'], row['path']
    corners = json.loads((ROOT / 'evidence/max_reference148/Corner_Bindings.json').read_text())
    visual = json.loads((ROOT / 'evidence/max_reference148/Personal_Inspection.json').read_text())
    assert corners['native_routes_completed'] == 38 and not corners['visual_review_pending']
    assert visual['personally_reviewed_choices'] == list(range(1, 39))
    assert json.loads((ROOT / 'evidence/max_reference148/ISM_Corner_Bindings.json').read_text())['personally_reviewed']
    players = {}
    with zipfile.ZipFile(parent) as archive:
        assert archive.testzip() is None
        build = json.loads(archive.read('BUILD_MANIFEST.json'))
        patch = json.loads(archive.read('PATCH_MANIFEST.json'))
        previous = {row['path']: row for row in patch['files']}
        payload = {}
        for name in archive.namelist():
            if name in {'BUILD_MANIFEST.json', 'PATCH_MANIFEST.json'}:
                continue
            data = archive.read(name)
            assert digest(data) == previous[name]['sha256'], name
            if name.startswith('READ_ME_BETA_02_PATCH_'):
                continue
            target = 'Verification/Historical_Patch19/' + name.removeprefix('Verification/') if name.startswith('Verification/') else name
            payload[target] = data
        retained = {name: digest(payload[name]) for name in ['AlphaSaturn.exe', 'AlphaNaomi.exe', 'AlphaDreamcast.exe']}
    for name, folder in [('AlphaAnthology.exe', 'collection_windows'), ('AlphaMax.exe', 'max_windows'), ('AlphaPublicity.exe', 'publicity_windows')]:
        path = ROOT / 'build' / folder / name
        receipt = verify_link(path)
        data = path.read_bytes()
        pe = struct.unpack_from('<I', data, 60)[0]
        assert data[:2] == b'MZ' and data[pe:pe+6] == b'PE\0\0d\x86'
        assert struct.unpack_from('<H', data, pe+24+68)[0] == 2
        assert struct.unpack_from('<I', data, pe+8)[0] == 0 and b'Beta 02 Patch 20' in data
        payload[name] = data
        players[name] = dict(sha256=digest(data), bytes=len(data), checked_objects=receipt['objects'],
                             link_receipt_sha256=sha(path.with_suffix('.build.json')), windows_x64_gui=True)
    assert retained['AlphaSaturn.exe'] == '68b90fff924874abc7cab05ef17aa294caf541d6fe399492f628e03353eba229'
    assert retained['AlphaNaomi.exe'] == 'd3c87fa9e5d068d6e20fdeb73f3130f97fd5253a1bcb1d9aa27f37c048bd8185'
    assert retained['AlphaDreamcast.exe'] == '0dc21dccaa8e77fc72ffe43d4dd7ea745f193d5bb75437caff6a8ce922f9e4cc'
    out = ROOT / 'evidence/test20'
    out.mkdir(parents=True, exist_ok=True)
    proof = dict(passed=True, current_test_build=True, parent_patch19_sha256=PARENT_SHA,
                 players=players, retained_parent_components=retained,
                 MAX_stage_routes=38, MAX_inspected_corner_images=76,
                 protected_MAX_sources=328, current_source_baseline=148,
                 version20_packaging_delta=True,
                 version_header_sha256=sha(ROOT / 'src/build_version.h'),
                 packager_source_sha256=sha(Path(__file__)), windows_runtime_measured=False,
                 remaining_tasking_continues=True, timestamp_authorized_reuse=False)
    (out / 'Windows_Build_Verification.json').write_text(json.dumps(proof, indent=2) + '\n')
    directories = ['alpha_gold', 'publicity_gold', 'zero2alpha_gold', 'gold_reference142',
                   'alpha2_reference143', 'alpha3_reference144', 'upper_reference145',
                   'hyper_reference146', 'max_reference148']
    for folder in directories:
        for path in sorted((ROOT / 'evidence' / folder).glob('*')):
            if path.is_file() and path.suffix in {'.json', '.png'}:
                if path.name.startswith('Working_') or 'Windows' in path.name:
                    continue
                payload['Verification/Current_20/Reference_Audits/' + folder + '/' + path.name] = path.read_bytes()
    payload['Verification/Current_20/Windows_Build_Verification.json'] = (out / 'Windows_Build_Verification.json').read_bytes()
    payload['Screenshots/MAX_Reviewed_Stage_And_Meter_Captures.html'] = (ROOT.parent / 'MAX_Reviewed_Stage_And_Meter_Captures.html').read_bytes()
    payload['READ_ME_BETA_02_PATCH_20_TEST.txt'] = (ROOT / 'docs/READ_ME_BETA_02_PATCH_20_TEST.txt').read_bytes()
    assert all(not forbidden(name) and Path(name).suffix.lower() not in {'.vmu', '.vms', '.vmi', '.dci'} for name in payload)
    assert all(digest(payload[name]) == value for name, value in retained.items())
    versions = dict(build['component_versions'])
    for name in players:
        versions[name] = 'Beta 02 Patch 20'
    for name, version in versions.items():
        assert version.encode() in payload[name], name
    baseline = {row['path']: row for row in build['files'] if not row['path'].startswith(('Verification/', 'READ_ME_BETA_02_PATCH_')) and not forbidden(row['path'])}
    rows = []
    for name, data in sorted(payload.items()):
        row = dict(path=name, bytes=len(data), sha256=digest(data))
        baseline[name] = row
        rows.append(dict(row, previous_sha256=previous.get(name, {}).get('previous_sha256'), parent_payload_sha256=previous.get(name, {}).get('sha256')))
    build.update(build='Ultimate Street Fighter Alpha Anthology Beta 02 Patch 20 Test',
                 patch_number=20, source_checkpoint=148, source_baseline_checkpoint=148,
                 source_delta='Patch20 version header and packaging over148', official_beta_build=False,
                 current_test_build=True, fresh_build=False, release_type='owner-requested cumulative Windows test',
                 component_versions=versions, files=[baseline[n] for n in sorted(baseline)],
                 changed_executable_build_receipts_verified=True, windows_execution_verified=False,
                 hyper_audio_payloads=0, user_save_payloads=0, remaining_tasking_continues=True)
    patch.update(build=build['build'], patch_number=20, source_checkpoint=148, source_baseline_checkpoint=148,
                 source_delta='Patch20 version header and packaging over148',
                 files=rows, component_versions=versions, windows_execution_verified=False,
                 current_test_build=True, cumulative=True,
                 installation='Extract beside AlphaAnthology.exe in the existing Beta01 folder and replace supplied files; retain games, saves, preferences and HYPER Opus.')
    output = ROOT.parent / 'Alpha_Anthology_Beta_02_Patch_20_Test_Windows_x64.zip'
    assert not output.exists(), 'Delivered test packages are immutable'
    pending = output.with_suffix('.partial.zip')
    with zipfile.ZipFile(pending, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        for name, data in sorted(payload.items()):
            archive.writestr(name, data)
        archive.writestr('BUILD_MANIFEST.json', json.dumps(build, indent=2) + '\n')
        archive.writestr('PATCH_MANIFEST.json', json.dumps(patch, indent=2) + '\n')
    with zipfile.ZipFile(pending) as archive:
        assert archive.testzip() is None and len(archive.namelist()) == len(set(archive.namelist()))
        for row in rows:
            assert digest(archive.read(row['path'])) == row['sha256'], row['path']
    pending.replace(output)
    report = dict(passed=True, path=str(output), bytes=output.stat().st_size, sha256=sha(output),
                  component_versions=versions, parent_patch19_preserved=True, cumulative_over_Beta01=True,
                  game_media_payloads=0, HYPER_audio_payloads=0, save_payloads=0,
                  windows_runtime_measured=False, tasking_continues=True)
    (out / 'Package_Verification.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
