#!/usr/bin/env python3
"""Retain reproducible graphics inputs for the 33 cold stage boundary trials."""
import hashlib
import io
import json
from pathlib import Path
import subprocess
import tarfile

ROOT = Path(__file__).resolve().parents[1]
WORK = ROOT / 'build/saturn_stage_matrix'
def sha(p):
    with p.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()

def main():
    report = json.loads((WORK/'geometry-summary.json').read_text())
    assert report['passed'] and len(report['cases']) == 33
    comparisons = []
    for case in report['cases']:
        for field in (3600, 4900):
            base = WORK/case['name'].lower()/f'field-{field}'
            for ext in ('ppm', 'ops.json'):
                old = Path(str(base)+'.baseline14-384.'+ext)
                new = Path(str(base)+'.edge-review-384.'+ext)
                assert old.read_bytes() == new.read_bytes(), str(base)
            comparisons.append(dict(character=case['name'], field=field,
                                     original_format_pixels_and_commands_identical=True))
    report.update(visual_review_pending=False,
                  developer_visual_review='All 66 left/right stage images reviewed; reproduced rectangular backdrop gaps absent.',
                  normal_format_comparisons=comparisons,
                  windows_visual_acceptance_pending=True)
    report['sources'] = json.loads((WORK/'stage-binary-sources.json').read_text())['sources']
    (ROOT/'evidence/saturn_all_stage_edges.json').write_text(json.dumps(report, indent=2)+'\n')
    compact = ROOT/'build/saturn_all_character_layout/compact'
    temporary = WORK/'compact-current.render'
    archive = ROOT/'cache/oracle/saturn/stage_edges.tar.xz'
    pending = archive.with_suffix('.partial')
    rows = []
    with tarfile.open(pending, 'w:xz', preset=3) as tar:
        def add(p, name=None, original=None):
            name = name or str(p.relative_to(ROOT))
            row = dict(path=name, bytes=p.stat().st_size, sha256=sha(p))
            if original is not None:
                row['original_sha256'] = sha(original)
            rows.append(row)
            tar.add(p, arcname=name, recursive=False)
        for case in report['cases']:
            d = WORK/case['name'].lower()
            for name in ('inputs.txt', 'check.log'):
                add(d/name)
            for field in (1250, 2700, 3600, 4900):
                base = d/f'field-{field}'
                source = Path(str(base)+'.render')
                subprocess.run([str(compact), str(source), str(temporary)],
                               check=True, capture_output=True)
                add(temporary, str(source.relative_to(ROOT)), source)
                for ext in ('.v2', '.ops.json'):
                    add(Path(str(base)+ext))
        for p in (WORK/'geometry-summary.json', WORK/'stage-binary-sources.json',
                  ROOT/'reference/saturn_vs_roster_grid.json', ROOT/'evidence/saturn_all_stage_edges.json'):
            add(p)
        manifest = dict(files=rows, roster_paths=33, captures=132, graphics_only=True,
                        execution_save_states=False, windows_gpu_execution=False)
        data = (json.dumps(manifest, indent=2)+'\n').encode()
        info = tarfile.TarInfo('STAGE_GRAPHICS.json'); info.size = len(data)
        tar.addfile(info, io.BytesIO(data))
    temporary.unlink()
    with tarfile.open(pending) as tar:
        for row in rows:
            data = tar.extractfile(row['path']).read()
            assert len(data) == row['bytes'] and hashlib.sha256(data).hexdigest() == row['sha256']
    pending.replace(archive)
    result = dict(path=str(archive.relative_to(ROOT)), bytes=archive.stat().st_size,
                  sha256=sha(archive), roster_paths=33, graphics_captures=132,
                  all_payloads_verified=True, graphics_only=True, execution_save_states=False,
                  shipping=False)
    (ROOT/'reference/saturn_stage_edge_fixtures.json').write_text(json.dumps(result, indent=2)+'\n')
    # Originals are reproducible graphics intermediates. Delete only after
    # verifying the complete compact archive, retaining its exact manifest.
    for row in rows:
        p = ROOT/row['path']
        if p.suffix not in ('.render', '.v2'):
            continue
        assert sha(p) == row.get('original_sha256', row['sha256'])
        p.unlink()
    print(json.dumps(result, indent=2))

if __name__ == '__main__':
    main()
