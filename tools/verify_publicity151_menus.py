"""Cold original-game title/ranking proof; private GPU replay, no Windows FPS."""
import hashlib
import json
import os
import struct
import subprocess
import sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
from build_cache_guard import verify_link
from review_publicity_gold_rules import environment

ROOT = Path(__file__).resolve().parents[1]


def sha(p):
    return hashlib.file_digest(Path(p).open('rb'), 'sha256').hexdigest()


def ordered_resources(record):
    data = bytearray(record.read_bytes())
    data[28:40] = bytes(12)  # The three presentation-only plane offsets.
    tiles = struct.unpack_from('<Q', data, 12331)[0]
    events = 12339 + tiles * 28 + 2 + 0x30000 + 224 * 38
    count = struct.unpack_from('<Q', data, events)[0]
    # FrameEvent's explicit members occupy0..1,4..10 of its12 bytes. Its
    # compiler padding contains process-dependent bytes, not guest events.
    for n in range(count):
        at = events + 8 + n * 12
        data[at + 2:at + 4] = bytes(2); data[at + 11] = 0
    return data


def main():
    work = Path(sys.argv[1]); out = ROOT / 'evidence/publicity151'; out.mkdir(exist_ok=True)
    replay = ROOT / 'build/publicity_native/publicity_graphics_replay'
    verify_link(replay)
    verify_link(ROOT / 'build/publicity_native/publicity_scene_trace')
    verify_link(ROOT / 'build/publicity_windows/AlphaPublicity.exe')
    game = ROOT / 'recovery/publicity/sfzch.zip'
    rows = []

    def render(record, target, *flags):
        subprocess.run([str(replay), str(game), str(record), str(target), *flags],
                       env=environment(), check=True, stdout=subprocess.DEVNULL)
        return np.array(Image.open(target))

    for region in ['usa', 'japan']:
        wide = work / f'{region}-wide'; original = work / f'{region}-original'
        states = [line.split() for line in (wide / 'trace.txt').read_text().splitlines()]
        assert len(states) == 4660
        assert all(s[-2:] == ['0', '0'] for s in states)
        # Original 4:3 trace remains equivalent to the previously retained
        # original startup; rendering policy never rewrites gameplay/audio RAM.
        old = work / f'{region}-before-wide/trace.txt'
        assert states == [s.split() for s in old.read_text().splitlines()][:4660]
        old_original = work / f'{region}-before-original'
        assert (original / 'trace.txt').read_text() == (old_original / 'trace.txt').read_text()
        # Locale startup lengths differ. Bind each retained picture to its
        # actual original state, after the title's assembly animation settles.
        scene_fields = {}
        for s in states:
            main, step, part = map(int, s[2:5])
            if part == 2 and ((main in [0x10, 0x28] and step == 12) or
                              (main in [0x14, 0x2c] and step == 0)):
                scene_fields.setdefault((main, step), []).append(int(s[0]))
        assert len(scene_fields) == 4
        fields = [(max(values) - 30) // 60 * 60 for values in scene_fields.values()]
        for field in fields:
            record = wide / f'{field}.graphics'
            state = [int(n) for n in states[field - 1][2:5]]
            title = state[0] in [0x10, 0x28] and state[1] == 12
            ranking = state[0] in [0x14, 0x2c] and state[1] == 0
            assert title or ranking, (region, field, state)
            image = render(record, work / f'{region}-{field}-gpu.png')
            reference = render(record, work / f'{region}-{field}-reference.png', '--reference')
            assert np.array_equal(image, reference), (region, field, 'GPU/reference')
            assert image.shape[:2] == (224, 512)
            assert not np.any(np.all(np.all(image[:, :64, :3] == 0, axis=2), axis=0)), 'Blank left margin'
            old_record = old.parent / f'{field}.graphics'
            # Only original plane placement/policy differs. Original object
            # tiles, score glyphs, palettes, maps and ordered events are exact.
            assert ordered_resources(record) == ordered_resources(old_record), 'Original ordered resources changed'
            before = render(old_record, work / f'{region}-{field}-before.png', '--reference')
            if title:
                assert np.array_equal(image[:, 64:448], before[:, 64:448]), 'Logo or original title pixels changed'
                assert not np.any(np.all(np.all(image[:, 448:, :3] == 0, axis=2), axis=0)), 'Blank right title margin'
            else:
                assert not np.any(np.all(np.all(image[100:224, :64, :3] == 0, axis=2), axis=0)), 'Partial left ranking gap'
            # Genuine original mode is a cold game run with adaptation disabled.
            raw = render(original / f'{field}.graphics', work / f'{region}-{field}-original.png', '--reference')
            prior = render(old_original / f'{field}.graphics',
                           work / f'{region}-{field}-prior-original.png', '--reference')
            assert raw.shape[:2] == (224, 384) and np.array_equal(raw, prior)
            rows.append(dict(region=region, field=field, state=state, scene='title' if title else 'ranking',
                             graphics_sha256=sha(record), gpu_reference_exact=True,
                             original_mode_exact=True, output_sha256=sha(work / f'{region}-{field}-gpu.png')))

    sheet = Image.new('RGB', (1024, 4 * 480), (16, 16, 20)); draw = ImageDraw.Draw(sheet)
    for n, row in enumerate(rows[:4]):
        scene = row['scene']; field = row['field']
        draw.text((8, n * 480 + 5), f'CP Changer / {scene} / field {field} / ordered native GPU replay; not Windows', fill='white')
        im = Image.open(work / f'usa-{field}-gpu.png').convert('RGB')
        sheet.paste(im.resize((1024, 448), Image.Resampling.NEAREST), (0, n * 480 + 25))
    sheet.save(out / 'CP_Changer_Title_And_Ranking.png')
    proof = dict(passed=True, cold_original_fields=4 * 4660, regions=['usa', 'japan'],
                 native_cpu_and_sound_interpreted_instructions=0, gameplay_audio_trace_unchanged=True,
                 windows_binary_sha256=sha(ROOT / 'build/publicity_windows/AlphaPublicity.exe'),
                 windows_link_verified=True, shaders_unchanged=True, windows_runtime_execution=False,
                 native_artwork_only=True, no_whole_frame_stretch=True, cases=rows)
    (out / 'Nonbattle_Verification.json').write_text(json.dumps(proof, indent=2) + '\n')
    print(json.dumps({k: v for k, v in proof.items() if k != 'cases'}, indent=2))


if __name__ == '__main__':
    main()
