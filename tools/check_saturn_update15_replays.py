#!/usr/bin/env python3
"""Recheck retained graphics against current production command generation."""
import hashlib
import json
from pathlib import Path
import subprocess
import struct
import tarfile

ROOT = Path(__file__).resolve().parents[1]
WORK = ROOT/'build/saturn_update15_replays'
RUNNER = ROOT/'build/saturn_native_scene/replay'
def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()
def read(p):
    return json.loads(p.read_text())
def same(a, b):
    assert a.read_bytes() == b.read_bytes(), (str(a), str(b))

def main():
    WORK.mkdir(exist_ok=True)
    # Build once from the current production canvas and literal composition
    # shader. The C texture oracle is developer-only and is never shipped.
    first = ROOT/'build/saturn_intro_title/current-wide/field-1960'
    with (WORK/'compile.log').open('w') as log:
        subprocess.run(['python3', str(ROOT/'tools/replay_saturn_scene.py'),
                        '--suffix', '.update15', str(first)], check=True,
                       stdout=log, stderr=log, cwd=ROOT)
    def replay(bases):
        with (WORK/'replay.log').open('a') as log:
            subprocess.run([str(RUNNER), '.update15', *map(str, bases)],
                           check=True, stdout=log, stderr=log, cwd=ROOT)
    roster = []
    archive = ROOT/'cache/oracle/saturn/all_character_layout.tar.xz'
    assert sha(archive) == read(ROOT/'reference/saturn_all_character_layout_fixtures.json')['sha256']
    with tarfile.open(archive, 'r|xz') as tar:
        pending = {}
        for member in tar:
            p = Path(member.name)
            if p.suffix not in ('.render', '.v2'):
                continue
            assert p.parts[:2] == ('build', 'saturn_all_character_layout')
            out = WORK/'roster'/p.parts[2]/p.name
            out.parent.mkdir(parents=True, exist_ok=True)
            out.write_bytes(tar.extractfile(member).read())
            key = str(out.with_suffix(''))
            pending.setdefault(key, set()).add(p.suffix)
            if pending[key] != {'.render', '.v2'}:
                continue
            base = Path(key); replay([base])
            old = ROOT/'build/saturn_all_character_layout'/p.parts[2]/base.name
            for width in (384, 512):
                for ext in ('ppm', 'ops.json'):
                    same(Path(str(base)+f'.update15-{width}.{ext}'),
                         Path(str(old)+f'.corrected-{width}.{ext}'))
            roster.append(dict(character=p.parts[2], field=int(base.name[6:]),
                               both_format_pixels_and_commands_match_corrected_reference=True))
            for generated in base.parent.glob(base.name+'.*'):
                generated.unlink()
            del pending[key]
    assert not pending and len(roster) == 99
    print('Current roster replay: 99 captures / 198 images identical', flush=True)
    transitions = read(ROOT/'evidence/saturn_transition_layout.json')['cases']
    versus = read(ROOT/'evidence/saturn_versus_layout.json')['cases']
    round_cases = []
    for rows, suffix in ((transitions, '.wide'), (versus, '.versus')):
        bases = [ROOT/r['capture'] for r in rows]
        replay(bases)
        for base in bases:
            for width in (384, 512):
                # Geometry/texture commands must be identical. Background
                # cover in actual battle is checked by the stage matrix.
                a = read(Path(str(base)+f'{suffix}-{width}.ops.json'))
                b = read(Path(str(base)+f'.update15-{width}.ops.json'))
                if width == 512 and a != b:
                    raw = Path(str(base)+'.render').read_bytes()
                    phase = raw[5255152+0x5da70:5255152+0x5da90]
                    if (phase[9],phase[13],phase[17]) == (2,1,1):
                        # The original timeline also includes the map's
                        # parked offscreen sprites. Only its right system
                        # clip changes; their positions/materials do not.
                        assert len(a) == len(b)
                        params = struct.unpack('<800I', Path(str(base)+'.v2').read_bytes()[8:3208])
                        right = params[784]+params[786]-1
                        for before, after in zip(a,b):
                            expected = before['words'].copy()
                            expected[19] = min(expected[19], right)
                            assert expected == after['words'], str(base)
                        continue
                    # Retained transition timelines also include the later
                    # ROUND backing. Its newly extended rows are intentional;
                    # every lettering and ISM command still has to match.
                    extra = [o for o in b if (o['words'][18] >> 20 & 15) == 12
                             and o['chr'] in (0xfe00, 0x10400, 0x10500)
                             and (o['xy'][2] < 64 or o['xy'][0] >= 448)]
                    kept = [o for o in b if o not in extra]
                    assert len(extra) == 24 and len(kept) == len(a), str(base)
                    caps = 0
                    for before, after in zip(a, kept):
                        expected = before['words'].copy()
                        if before['chr'] == 0x10400 and before['xy'] == [64,104,79,104,79,119,64,119]:
                            expected[10] = 0x10500; caps += 1
                        assert expected == after['words'], str(base)
                    assert caps == 1
                    round_cases.append(str(base.relative_to(ROOT)))
                else:
                    assert a == b, str(base)
            same(Path(str(base)+'.update15-384.ppm'), Path(str(base)+suffix+'-384.ppm'))
    print('Retained ISM / VS geometry and 4:3 images identical', flush=True)
    intro = [ROOT/'build/saturn_intro_title/current-wide'/f'field-{f}'
             for f in (1800,1880,1920,1960,2000,2040,2060,2066,2080,2220)]
    other = [ROOT/p for p in (
        'build/saturn_ready/field-2280', 'build/saturn_ready/field-2360',
        'build/saturn_ready/japanese/field-2360', 'build/saturn_match_flow/field-7000',
        'build/saturn_match_flow/field-7500', 'build/saturn_match_flow/field-8000',
        'build/saturn_outcome/japanese/field-7500', 'build/saturn_outcome/japanese/field-7800',
        'build/saturn_continue/field-8200', 'build/saturn_continue/field-8300',
        'build/saturn_continue/field-8400', 'build/saturn_continue/field-8500',
        'build/saturn_continue/field-8600', 'build/saturn_continue/field-8800',
        'build/saturn_reported_scenes/map-arcade/field-1450',
        'build/saturn_reported_scenes/map-arcade/field-1500',
        'build/saturn_reported_scenes/map-arcade/field-1550')]
    replay(intro+other)
    report = dict(passed=True, roster=roster, roster_image_comparisons=198,
                  retained_ism_frames=len(transitions), retained_versus_frames=len(versus),
                  retained_ism_and_versus_geometry_unchanged=True,
                  later_round_backing_cases=round_cases,
                  current_intro_captures=[str(p.relative_to(ROOT)) for p in intro],
                  current_other_captures=[str(p.relative_to(ROOT)) for p in other],
                  scope='Developer graphics references; CPU execution is never resumed from these files.',
                  windows_gpu_execution=False, windows_visual_acceptance_pending=True,
                  sources={str(p.relative_to(ROOT)):sha(p) for p in
                    [ROOT/'src/saturn'/n for n in ('gpu_canvas.cpp','scene_layout.h','select_layout.h',
                     'story_layout.h','round_layout.h','transition_layout.h','versus_layout.h',
                     'outcome_layout.h','battle_layout.h','canvas_raster.c','shaders/vdp2.hlsl')]+
                    [ROOT/'tests/saturn_scene_native_replay.cpp', Path(__file__)]})
    (ROOT/'evidence/saturn_update15_scene_replays.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k not in ('sources','roster')},indent=2))

if __name__ == '__main__':
    main()
