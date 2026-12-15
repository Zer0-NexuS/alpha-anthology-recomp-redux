"""Bind completed MAX147 sweep pictures to the camera of their exact field.

This creates private raster inspection sheets. It never infers personal visual
acceptance from a controller route or a measured run-wide camera range.
"""
from pathlib import Path
import hashlib
import json
import re
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'evidence/max_reference148'
PROBE = 'b092ee6f1e1690f867144adca90fe87526cd72ea8bbd7d7557b7d27688e407f5'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    groups = [(ROOT / 'build/max_reference147/final', ROOT / 'build/max_reference147/final-evidence'),
              (Path('/dev/shm/alpha-max147-remaining-tour'), Path('/dev/shm/alpha-max147-remaining-evidence'))]
    cases = {}
    for work, logs in groups:
        assert sha(work / 'max_boot_frozen') == PROBE
        report = json.loads((logs / 'verification.json').read_text())
        for route in report['records']:
            choice = route['choice']
            assert choice not in cases and route['route_passed']
            log = logs / f'{choice:02}.log'
            text = log.read_text()
            assert re.search(r'MAX_BOOT status=77 .*missing=0 bad_memory=0 vblank=7500', text)
            images = []
            for field, side in [(5200, 'left'), (6000, 'right')]:
                camera = re.search(rf'MAX_CAMERA_ROUTE frame={field} x=(-?\d+) left=(-?\d+) right=(-?\d+)', text)
                assert camera, (choice, field)
                x, left, right = map(int, camera.groups())
                assert x == (left if side == 'left' else right), (choice, field, x, left, right)
                src = work / f'{choice:02}/frame.ppm.{field:06}.ppm'
                image = Image.open(src)
                assert image.size == (512, 224)
                dest = OUT / f'{choice:02}_{side}.png'
                image.save(dest)
                images.append(dict(field=field, side=side, camera=x, left=left, right=right,
                                   raw_sha256=sha(src), png=dest.name, png_sha256=sha(dest)))
            cases[choice] = dict(choice=choice, stage=route['expected_stage'], images=images,
                                 trace_sha256=sha(log), input_sha256=route['input_sha256'],
                                 visual_review_pending=True)
    font = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 15)
    sheets = []
    for start in range(1, 39, 4):
        choices = list(range(start, min(start + 4, 39)))
        if any(choice not in cases for choice in choices):
            continue
        sheet = Image.new('RGB', (1040, 40 + len(choices) * 260), (16, 19, 24))
        draw = ImageDraw.Draw(sheet)
        draw.text((8, 5), 'MAX147 full-stage sweep — native developer raster / Windows runtime not pictured', font=font, fill='white')
        for row, choice in enumerate(choices):
            case = cases[choice]
            for col, frame in enumerate(case['images']):
                x, y = 8 + col * 520, 35 + row * 260
                caption = f"Choice{choice:02} / native stage{case['stage']:02} / {frame['side']} / camera{frame['camera']}"
                draw.text((x, y), caption, font=font, fill='white')
                sheet.paste(Image.open(OUT / frame['png']), (x, y + 24))
        path = OUT / f'Corners_{start:02}_{choices[-1]:02}.png'
        sheet.save(path)
        sheets.append(dict(file=path.name, choices=choices, sha256=sha(path)))
    report = dict(native_routes_completed=len(cases), required_routes=38,
                  probe_sha256=PROBE, exact_field_endpoint_bindings=True,
                  windows_gpu_execution=False, visual_review_pending=True,
                  cases=[cases[n] for n in sorted(cases)], sheets=sheets)
    (OUT / 'Corner_Bindings.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(dict(completed=len(cases), sheets=sheets), indent=2))


if __name__ == '__main__':
    main()
