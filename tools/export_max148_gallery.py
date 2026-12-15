"""Export a self-contained gallery so screenshot delivery has no image links."""
from pathlib import Path
import base64
import hashlib
import html
import json

ROOT = Path(__file__).resolve().parents[1]


def main():
    source = ROOT / 'evidence/max_reference148'
    corners = json.loads((source / 'Corner_Bindings.json').read_text())
    review = json.loads((source / 'Personal_Inspection.json').read_text())
    meters = json.loads((source / 'ISM_Corner_Bindings.json').read_text())
    assert corners['native_routes_completed'] == 38
    assert review['personally_reviewed_choices'] == list(range(1, 39))
    assert meters['personally_reviewed']
    paths = [source / row['file'] for row in corners['sheets']]
    assert len(paths) == 10
    paths.append(source / 'MAX_All_Three_ISM_Meters.png')
    parts = ['<!doctype html><html lang="en"><meta charset="utf-8">',
             '<meta name="viewport" content="width=device-width,initial-scale=1">',
             '<title>MAX reviewed stage and meter captures</title>',
             '<style>body{background:#101318;color:#fff;font:17px system-ui;margin:24px auto;max-width:1100px;padding:0 16px}img{display:block;max-width:100%;height:auto;margin:12px auto}section{margin:32px 0}p{line-height:1.6;color:#dce2e9}code{overflow-wrap:anywhere}</style>',
             '<h1>MAX — reviewed stage and meter captures</h1>',
             '<p>38 selectable native stages, 76 camera-bound corner pictures, and six A/X/V-ISM meter pictures. Every final image was personally inspected. All images are embedded in this file and can be viewed offline.</p>',
             '<p>These are native developer reference rasters, not Windows hardware screenshots or FPS measurements. The game retains its own stage artwork. The private Windows candidate was built and checked separately; no new player package is delivered here.</p>']
    files = []
    for path in paths:
        data = path.read_bytes()
        files.append(dict(name=path.name, sha256=hashlib.sha256(data).hexdigest(), bytes=len(data)))
        label = html.escape(path.stem.replace('_', ' '))
        parts += [f'<section><h2>{label}</h2>',
                  f'<img alt="{label}" src="data:image/png;base64,{base64.b64encode(data).decode()}"></section>']
    parts += ['<p>Each stage uses field5200 at its measured left camera256 and field6000 at its measured right camera640. These are exact-field checks, not labels inferred from a run-wide range. The two additional X/V-ISM runs use original menu input for both players.</p>',
              '<p>Accepted MAX timing, audio, GPU pipeline and shutdown sources remain unchanged. The original 4:3 comparison and checked build receipts are recorded in working source147; completed stage and meter evidence is recorded in working source148.</p></html>']
    target = ROOT.parent / 'MAX_Reviewed_Stage_And_Meter_Captures.html'
    target.write_text('\n'.join(parts) + '\n')
    report = dict(path=str(target), bytes=target.stat().st_size,
                  sha256=hashlib.sha256(target.read_bytes()).hexdigest(), images=files,
                  image_count=len(files), all_images_embedded=True, shipping_player=False)
    (source / 'Gallery_Export.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
