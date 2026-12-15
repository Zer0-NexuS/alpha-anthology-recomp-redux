"""Gate the MAX corner-motion release against source and accepted behavior."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
from build_cache_guard import verify_link, sha

ROOT = Path(__file__).resolve().parents[1]


def main():
    out = ROOT / 'evidence/max18'
    out.mkdir(parents=True, exist_ok=True)
    checks = json.loads((out / 'Motion_Verification.json').read_text())
    assert checks['passed'] and checks['moving_visual_review_completed']
    for row in checks['source_bindings']:
        assert sha(ROOT / row['path']) == row['sha256'], 'Stale motion evidence: ' + row['path']
    # A saved passing report must never replace the current motion contract.
    contract = ROOT / 'build/max18/view-shift-release'
    subprocess.run(['cc', '-std=c11', '-O2', str(ROOT / 'tests/max_view_shift.c'), '-o', str(contract)], check=True)
    current_motion = json.loads(subprocess.check_output([str(contract)], text=True))
    assert current_motion['passed'] and not current_motion['corner_rate_changes']
    subprocess.run(['python3', str(ROOT / 'tests/build_cache_guard.py')], check=True)
    protected = json.loads((out / 'Accepted_Patch17_Protection.json').read_text())
    for row in protected['files']:
        assert sha(ROOT / row['path']) == row['sha256'], row['path']
    for script in ['precompile_max_shaders.py', 'precompile_saturn_shaders.py']:
        subprocess.run(['python3', str(ROOT / 'tools' / script), '--check'], check=True)
    players = {}
    for name, folder in [('AlphaMax.exe', 'max_windows'), ('AlphaAnthology.exe', 'collection_windows')]:
        path = ROOT / 'build' / folder / name
        receipt = verify_link(path)
        data = path.read_bytes()
        pe = struct.unpack_from('<I', data, 0x3c)[0]
        assert data[:2] == b'MZ' and data[pe:pe+6] == b'PE\0\0d\x86'
        assert struct.unpack_from('<H', data, pe + 24 + 68)[0] == 2
        assert struct.unpack_from('<I', data, pe + 8)[0] == 0
        assert b'Beta 02 Patch 18' in data
        players[name] = dict(sha256=sha(path), bytes=len(data), checked_objects=receipt['objects'],
                             content_bound_link_receipt_sha256=sha(path.with_suffix('.build.json')))
    sdk = ROOT / 'build/psp_windows_sdk/libpsprecomp.a'
    verify_link(sdk)
    max_path = ROOT / 'build/max_windows/AlphaMax.exe'
    binary = max_path.read_bytes()
    for blob in (ROOT / 'cache/max/shaders').glob('*.cso'):
        assert blob.read_bytes() in binary, blob.name
    presentation = ROOT / 'cache/saturn/shaders/presentation.cso'
    assert presentation.read_bytes() in binary
    tool = Path('/tmp/alpha-windows-toolchain/llvm-mingw-20261202-ucrt-ubuntu-22.04-x86_64/bin/llvm-nm')
    output = subprocess.check_output([str(tool), '--defined-only', str(max_path)], text=True)
    defined = {line.split()[-1] for line in output.splitlines() if line.split()}
    forbidden = {'psp_render_software', 'psp_tex_fetch', 'sw_draw', 'sw_tri', 'sw_sprite'}
    assert not defined.intersection(forbidden)
    proof = dict(passed=True, players=players, protected_accepted_source_files=len(protected['files']),
                 target_hz=59.637405, fps_parent_owner_accepted=True,
                 fps_scheduling_code_unchanged=True, audio_and_gpu_shaders_unchanged=True,
                 objects_and_transitive_dependencies_content_verified=True,
                 timestamp_based_reuse=False, stale_embedded_shader_rejected=True,
                 software_player_renderer=False, windows_x64_gui=True,
                 windows_execution_of_patch18_measured=False,
                 linked_sdk_sha256=sha(sdk))
    (out / 'Windows_Build_Verification.json').write_text(json.dumps(proof, indent=2) + '\n')
    print(json.dumps(proof, indent=2))


if __name__ == '__main__':
    main()
