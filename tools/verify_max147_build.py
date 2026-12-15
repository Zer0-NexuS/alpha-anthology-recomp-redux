"""Verify the MAX scenery candidate without claiming Windows runtime results."""
import json
from pathlib import Path
import struct
import subprocess
from build_cache_guard import sha, verify_link

ROOT = Path(__file__).resolve().parents[1]


def main():
    out = ROOT / 'evidence/max_reference147'
    out.mkdir(parents=True, exist_ok=True)
    protected = json.loads((ROOT / 'evidence/max18/Accepted_Patch17_Protection.json').read_text())
    for row in protected['files']:
        assert sha(ROOT / row['path']) == row['sha256'], row['path']
    for name in ['precompile_max_shaders.py', 'precompile_saturn_shaders.py']:
        subprocess.run(['python3', str(ROOT / 'tools' / name), '--check'], check=True)
    subprocess.run(['python3', str(ROOT / 'tests/build_cache_guard.py')], check=True)
    players = {}
    for folder, name, objects in [('max_windows', 'AlphaMax.exe', 316),
                                  ('collection_windows', 'AlphaAnthology.exe', None)]:
        path = ROOT / 'build' / folder / name
        receipt = verify_link(path)
        if objects is not None:
            assert receipt['objects'] == objects
        data = path.read_bytes()
        pe = struct.unpack_from('<I', data, 0x3c)[0]
        assert data[:2] == b'MZ' and data[pe:pe+6] == b'PE\0\0d\x86'
        assert struct.unpack_from('<H', data, pe + 24 + 68)[0] == 2
        assert struct.unpack_from('<I', data, pe + 8)[0] == 0
        assert b'Beta 02 Patch 19' in data
        players[name] = dict(sha256=sha(path), bytes=len(data), checked_objects=receipt['objects'],
                             link_receipt_sha256=sha(path.with_suffix('.build.json')))
    assert players['AlphaAnthology.exe']['sha256'] == 'c3c3eb3c8de9732ba01460ff5ce7cffcd5dc55e8e0852272a69b78b0b5291c12'
    sdk = ROOT / 'build/psp_windows_sdk/libpsprecomp.a'
    verify_link(sdk)
    binary = (ROOT / 'build/max_windows/AlphaMax.exe').read_bytes()
    for blob in (ROOT / 'cache/max/shaders').glob('*.cso'):
        assert blob.read_bytes() in binary, blob.name
    assert (ROOT / 'cache/saturn/shaders/presentation.cso').read_bytes() in binary
    nm = Path('/tmp/alpha-windows-toolchain/llvm-mingw-20261202-ucrt-ubuntu-22.04-x86_64/bin/llvm-nm')
    symbols = subprocess.check_output([str(nm), '--defined-only', str(ROOT / 'build/max_windows/AlphaMax.exe')], text=True)
    defined = {line.split()[-1] for line in symbols.splitlines() if line.split()}
    forbidden = {'psp_render_software', 'psp_tex_fetch', 'sw_draw', 'sw_tri', 'sw_sprite'}
    assert not defined.intersection(forbidden)
    probe = ROOT / 'build/max_native/max_boot'
    assert verify_link(probe)['objects'] == 312
    assert sha(probe) == 'b092ee6f1e1690f867144adca90fe87526cd72ea8bbd7d7557b7d27688e407f5'
    proof = dict(passed=True, source_checkpoint=147, shipping=False,
                 scope='Content-checked Windows x64 build; native geometry/raster diagnostics are separate.',
                 players=players, private_probe_sha256=sha(probe),
                 protected_accepted_source_files=len(protected['files']),
                 accepted_clocks_audio_gpu_pipeline_and_shutdown_unchanged=True,
                 linked_sdk_sha256=sha(sdk), windows_x64_gui=True,
                 excluded_symbols=sorted(forbidden), timestamp_based_reuse=False,
                 windows_gpu_execution=False, windows_runtime_fps_measured=False)
    sources = ['src/max/native_view_shift.h', 'src/max/native_stage_framing.h',
               'tools/generate_max_native_layout.py', 'tools/build_max.py',
               'tools/build_cache_guard.py', 'tests/max_background_view_shift.c',
               'tests/max_stage_envelopes.c', 'tests/max_view_shift.c',
               'tests/build_cache_guard.py', 'cache/max/native_layout/manifest.json',
               'cache/max/native_layout/stage_art_envelopes.json',
               'cache/max/native_layout/stage_sprite_follow.h',
               'third_party/a3mx_reference/src/core/stage/objects.c']
    proof['source_bindings'] = [dict(path=p, sha256=sha(ROOT / p)) for p in sources]
    (out / 'Windows_Build_Verification.json').write_text(json.dumps(proof, indent=2) + '\n')
    print(json.dumps(proof, indent=2))


if __name__ == '__main__':
    main()
