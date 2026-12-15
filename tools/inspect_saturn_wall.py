#!/usr/bin/env python3
"""Record real-input corner trajectories without altering the machine state."""
import argparse
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--manifest', type=Path, required=True)
    parser.add_argument('--name', required=True)
    parser.add_argument('--prefix', type=Path, required=True)
    parser.add_argument('--mode', choices=['reference', 'native'], default='reference')
    parser.add_argument('--audio-frames', type=int, required=True)
    parser.add_argument('--audio-sha', required=True)
    args = parser.parse_args()
    manifest = json.loads(args.manifest.read_text())
    case = next(c for c in manifest['cases'] if c['name'] == args.name)
    prefix = str(args.prefix)
    status = json.loads(Path(prefix + '.status.json').read_text())
    if not status['capture_ok'] or status['halted'] or status['viewport']['fault']:
        raise SystemExit('Corner trial failed; retain all diagnostics')
    high = Path(prefix + '.high.bin').read_bytes()
    policy = json.loads((ROOT / 'reference/saturn_player_bounds.json').read_text())

    def read(address, size, signed=False):
        offset = address - 0x06000000
        if not 0 <= offset <= len(high) - size:
            raise ValueError('Player/camera address outside captured WRAM')
        return int.from_bytes(high[offset:offset + size], 'big', signed=signed)

    players = []
    for base in policy['player_bases']:
        selector = read(base + 14, 1)
        if not 1 <= selector <= 3:
            raise ValueError('Trial did not end in the live combat player plane')
        camera = read(policy['camera_selector_table'] + selector * 4, 4) & 0x07ffffff
        origin = read(camera + 16, 2, True)
        x = read(base + 16, 4, True) / 65536
        y = read(base + 20, 4, True) / 65536
        canvas_x = x - origin + (status['viewport']['width'] - 384) / 2
        players.append(dict(base=f'{base:08X}', world_x=x, world_y=y,
                            camera=f'{camera:08X}', camera_origin_x=origin,
                            native_canvas_x=canvas_x, margin=read(base + 184, 2),
                            following_s16_16_words={str(i): read(base + i, 4, True) / 65536
                                                    for i in [24, 28, 32, 36]},
                            actor_bytes_512=high[base - 0x06000000:base - 0x06000000 + 512].hex()))
    row = dict(status=status, players=players, audio_frames=args.audio_frames,
               audio_sha256=args.audio_sha, image_sha256=sha(Path(prefix + '.png')),
               source_image_sha256=sha(Path(prefix + '.source.png')),
               sequence_sha256=sha(Path(case['sequence'])),
               memory={suffix: dict(bytes=Path(prefix + suffix).stat().st_size,
                                     sha256=sha(Path(prefix + suffix)))
                       for suffix in ['.high.bin', '.low.bin', '.cart.bin', '.render.bin']})
    if args.mode == 'native':
        reference = case['reference']
        differences = [k for k in ['players', 'audio_frames', 'audio_sha256', 'image_sha256',
                                   'source_image_sha256', 'sequence_sha256'] if row[k] != reference[k]]
        differences += ['status.' + k for k in ['state_sha256', 'fields', 'cycles', 'main_pc', 'viewport']
                        if status[k] != reference['status'][k]]
        row['different_fields'] = differences
        row['passed'] = not differences
    case[args.mode] = row
    case['status'] = args.mode + '-recorded'
    args.manifest.write_text(json.dumps(manifest, indent=2) + '\n')
    Path(prefix + '.inspection.json').write_text(json.dumps(row, indent=2) + '\n')
    for suffix in ['.cart.bin', '.render.bin']:
        Path(prefix + suffix).unlink()
    print(json.dumps(dict(name=args.name, mode=args.mode,
                          positions=[{k: p[k] for k in ['world_x', 'world_y', 'native_canvas_x']}
                                     for p in players], passed=row.get('passed'))), flush=True)
    if args.mode == 'native' and not row['passed']:
        raise SystemExit('Native corner trajectory differs from the port-policy reference')


if __name__ == '__main__':
    main()
