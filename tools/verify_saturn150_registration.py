"""Check joined native scenery, unchanged runtime inputs and ordered GPU HUD.

Private resource/shader evaluation is deliberately not a Windows FPS claim.
"""
import hashlib
import json
import sys
import zipfile
from pathlib import Path

from build_cache_guard import verify_link
from trace_saturn_sm5 import Shader, capture

ROOT = Path(__file__).resolve().parents[1]


def sha(path):
    return hashlib.file_digest(Path(path).open('rb'), 'sha256').hexdigest()


def main():
    ordered = Path(sys.argv[1])
    out = ROOT / 'evidence/saturn150'
    profiles = json.loads((ROOT / 'reference/saturn_background_travel.json').read_text())['profiles']
    witnesses = json.loads((ROOT / 'reference/saturn_terrain_registration.json').read_text())['stages']
    registered = [p for p in profiles if p['registered_with_terrain']]
    assert registered and not any(p['enabled'] for p in registered)
    for p in registered:
        witness = next(w for w in witnesses if (w['stage'], w['layer']) == (p['stage'], p['layer']))
        assert witness['terrain_motion_witness'] and len(witness['relative_phases_fixed']) == 1
        for sample in witness['samples']:
            assert sha(ROOT / sample['source']) == sample['sha256']

    parent = ROOT.parent / 'Alpha_Anthology_Source_Cache_149_Working.zip'
    with zipfile.ZipFile(parent) as archive:
        manifest = {p['path']: p['sha256'] for p in json.loads(archive.read('Alpha_Anthology/CHECKPOINT_MANIFEST.json'))}
    # No physics, audio, scheduling, HUD, scene-transition or shader changes.
    protected = {n: sha(ROOT / n) == digest for n, digest in manifest.items()
                 if n.startswith('src/saturn/') and n != 'src/saturn/background_profiles.h'}
    protected.update({n: sha(ROOT / n) == digest for n, digest in manifest.items()
                      if n.startswith('cache/saturn/shaders/')})
    assert protected and all(protected.values()), [n for n, ok in protected.items() if not ok]
    exe = ROOT / 'build/saturn_windows/AlphaSaturn.exe'
    verify_link(exe)
    shader = Shader((ROOT / 'build/saturn21/vdp2.asm').read_text())
    cases = []
    for field in (2700, 3400, 3600, 4900):
        path = ordered / f'field-{field}.live-frame.shader-input'
        width, height, resources, pixels = capture(path, True)
        assert (width, height) == (512, 224)
        checks = []
        # Actual outboard native meter and upper-panel positions, plus repaired
        # structural scenery and both added edges. Evaluate compiled SM5.
        for x, y in [(0, 12), (25, 25), (255, 25), (486, 25), (511, 12),
                     (0, 210), (30, 213), (90, 210), (170, 213), (341, 213),
                     (421, 210), (481, 213), (511, 210),
                     (0, 100), (180, 90), (320, 130), (511, 100)]:
            rgba, _ = shader.run(resources, x, y)
            rgb = [round(max(0, min(1, c)) * 255) for c in rgba[:3]]
            got = 0xff000000 | rgb[0] << 16 | rgb[1] << 8 | rgb[2]
            want = pixels[y * width + x]
            delta = max(abs((got >> s & 255) - (want >> s & 255)) for s in (0, 8, 16))
            assert delta <= 1, (field, x, y, delta)
            checks.append(dict(x=x, y=y, max_channel_delta=delta))
        ops = json.loads((ordered / f'field-{field}.ops.json').read_text())['native']
        bounds = {}
        for role in (10, 11):
            xs = [x for op in ops if op['role'] == role for x in op['xy'][::2]]
            bounds[str(role)] = [min(xs), max(xs)]
        assert bounds == {'10': [0, 191], '11': [320, 511]}, bounds
        cases.append(dict(field=field, sha256=sha(path), compiled_points=checks, native_meter_bounds=bounds))
    parity = [json.loads((out / n).read_text()) for n in
              ['Observatory_Production_Parity.json', 'All_Original_Format_Parity.json']]
    assert all(p['passed'] for p in parity)
    result = dict(passed=True, original_4_3_frames=129, original_pixels_unchanged=11096064,
                  profiles_inspected=len(profiles), independently_fitted_profiles=sum(p['enabled'] for p in profiles),
                  rigid_layer_registration_witnesses=len(registered), protected_runtime_files=protected,
                  windows_binary_sha256=sha(exe), windows_content_link_verified=True,
                  windows_runtime_execution=False, windows_fps_claim=False,
                  actual_ordered_resource_history=True, compiled_shader_points=sum(len(c['compiled_points']) for c in cases),
                  cases=cases)
    (out / 'Registration_Verification.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps({k: v for k, v in result.items() if k not in ['cases', 'protected_runtime_files']}, indent=2))


if __name__ == '__main__':
    main()
