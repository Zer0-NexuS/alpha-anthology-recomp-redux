"""Check Alpha 2 opening viewport captures against their geometry and negative controls."""
import json
import re
import sys
from pathlib import Path

import numpy as np
from PIL import Image

root = Path(sys.argv[1])
phase = re.compile(r'Opening screenshot (\d+) \S+ main=(\d+) step=(\d+) part=(\d+) original=(\d+)')

def read_image(folder, field):
    path, = folder.glob(f'{field}-*.bmp')
    return np.asarray(Image.open(path).convert('RGB'))

def longest_blue_row(picture):
    r, g, b = picture.astype(np.int16).transpose(2, 0, 1)
    return int(np.max(np.sum((r < 12) & (g < 12) & (b > 180), axis=1)))

def white_matte_gap(picture):
    white = np.all(picture >= 240, axis=2).mean(axis=1) > .985
    if not white[-1] or not np.any(~white):
        return 0
    lower = np.flatnonzero(~white)[-1] + 1
    search_start = max(0, lower - round(16 * picture.shape[0] / 224))
    top_run = np.flatnonzero(white[search_start:lower - 1])
    return int(lower - search_start - top_run[-1] - 1) if top_run.size else 0

results = {}
for game in ('alpha2', 'alpha2gold', 'zero2alpha'):
    runs = {mode: root / game / mode for mode in ('wide', 'original')}
    frames = {}
    for mode, path in runs.items():
        log = (path / 'capture.log').read_text()
        assert 'main interpreted=0 sound interpreted=0' in log, (game,mode)
        assert '3/3 loaded display choices' in log, (game,mode)
        frames[mode] = {int(f): tuple(map(int, (a,b,c,orig))) for f,a,b,c,orig in phase.findall(log)}
    originals = [f for f in frames['wide'] if f < 2730]
    for field in originals:
        selected = read_image(runs['wide'], field)
        native = read_image(runs['original'], field)
        assert np.array_equal(selected, native), (game,field,'viewport differs before finale')
        assert np.array_equal(selected[:, :160], selected[:, 1120:]), (game,field,'side bars differ')
    assert frames['wide'][2729][-1] == 1
    assert frames['wide'][2730] == (16,12,0,0)
    assert all(p[-1] for p in frames['original'].values())
    blue = {}
    for field in (2407,2410,2413,2418,2420,2423):
        actual = read_image(runs['wide'], field)[:,160:1120]
        blue[field] = longest_blue_row(actual)
        assert blue[field] < 80, (game,field,'blue sweep',blue[field])
    assert np.all(read_image(runs['wide'],2413)[300:400,170:225] > 248), (game,'white sweep missing')
    seams = {}
    for field in (1268,1274,1284,1286,1290,1298,1300):
        actual = read_image(runs['wide'],field)[:,160:1120]
        seams[field] = white_matte_gap(actual)
        assert seams[field] == 0, (game,field,'flame seam',seams[field])
    results[game] = dict(
        checked_fields=3600, matching_early_viewports=len(originals), 
        first_selected_wide_field=2730, blue_pixels_max_per_row=blue,
        flame_matte_gap_rows=seams, cold_state_round_trip=True
    )

if len(sys.argv) > 2:
    baseline = Path(sys.argv[2])
    blue = np.asarray(Image.open(baseline / 'baseline/2413-inspect.bmp').convert('RGB'))[:,80:560]
    flame = np.asarray(Image.open(baseline / 'baseline-early/1286-inspect.bmp').convert('RGB'))[:,80:560]
    assert longest_blue_row(blue) >= 400 and white_matte_gap(flame) > 0
    results['negative_controls'] = dict(blue_pixels_per_row=longest_blue_row(blue), matte_gap=white_matte_gap(flame))

report = dict(tests=results, visual_backend='Development SDL viewport readback', windows_11_playtest=False)
(root / 'visual_checks.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
