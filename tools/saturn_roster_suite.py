#!/usr/bin/env python3
"""Record original roster trials and compare independently compiled replays."""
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
    parser.add_argument('--index', type=int, required=True)
    parser.add_argument('--mode', choices=['reference', 'native'], required=True)
    parser.add_argument('--wide', action='store_true')
    parser.add_argument('--prefix', type=Path, required=True)
    parser.add_argument('--audio-frames', type=int, required=True)
    parser.add_argument('--audio-sha', required=True)
    parser.add_argument('--child-exit', type=int, required=True)
    parser.add_argument('--parent-high', required=True)
    args = parser.parse_args()
    suite = json.loads(args.manifest.read_text())
    case = suite['cases'][args.index]
    prefix = str(args.prefix)
    status = json.loads(Path(prefix + '.status.json').read_text())
    expected_parent = ('23dc88f5c551556e2f79d15a5fde362f7da140b2995d3091035af562ef470f7c'
                       if args.wide else
                       '38dede216159314d8fbaadf0ab943c102a3d30f8b0a44a9cc1282c08dd921b08')
    if (args.child_exit or args.parent_high != expected_parent or
            not status['capture_ok'] or status['halted'] or status['viewport']['fault']):
        raise SystemExit('Trial failed or modified its paused parent; retain diagnostics')
    if (status['viewport']['width'] != (512 if args.wide else 384) or
            status['viewport']['features'] != (7 if args.wide else 0)):
        raise SystemExit('State identity replay requires the same explicit screen policy')
    if len(args.audio_sha) != 64 or args.audio_frames <= 0:
        raise SystemExit('Missing trial stereo fingerprint')
    row = dict(status=status, audio_frames=args.audio_frames, audio_sha256=args.audio_sha,
               image_sha256=sha(Path(prefix + '.png')),
               source_image_sha256=sha(Path(prefix + '.source.png')),
               sequence_sha256=sha(Path(case['sequence'])))
    if args.mode == 'reference':
        row['actual_fetches'] = {
            suffix: dict(bytes=Path(prefix + suffix).stat().st_size,
                         sha256=sha(Path(prefix + suffix)))
            for suffix in ['.code.trace', '.windows.bin', '.sound.trace']}
        case['reference_wide' if args.wide else 'reference'] = row
        case['status'] = 'reference-wide-recorded' if args.wide else 'reference-recorded'
    else:
        reference = case['reference_wide' if args.wide else 'reference']
        differences = [key for key in ['audio_frames', 'audio_sha256', 'image_sha256',
                                       'source_image_sha256', 'sequence_sha256']
                       if row[key] != reference[key]]
        differences += ['status.' + key for key in ['state_sha256', 'fields', 'cycles', 'main_pc']
                        if status[key] != reference['status'][key]]
        row['different_fields'] = differences
        row['passed'] = not differences
        case['native_wide' if args.wide else 'native'] = row
        case['status'] = 'native-matched' if not differences else 'native-different'
    suite['reference_cases'] = sum('reference' in c for c in suite['cases'])
    suite['reference_wide_cases'] = sum('reference_wide' in c for c in suite['cases'])
    suite['native_matched_cases'] = sum(c.get('native', {}).get('passed', False)
                                        for c in suite['cases'])
    suite['complete'] = suite['native_matched_cases'] == len(suite['cases'])
    suite['native_comparison_pending'] = not suite['complete']
    args.manifest.write_text(json.dumps(suite, indent=2) + '\n')
    print(json.dumps(dict(index=args.index, name=case['name'], status=case['status'],
                          reference_cases=suite['reference_cases'],
                          reference_wide_cases=suite['reference_wide_cases'],
                          native_matched_cases=suite['native_matched_cases'],
                          total=len(suite['cases']))), flush=True)
    if args.mode == 'native' and not row['passed']:
        raise SystemExit('Native replay differs from original state, stereo or frame')


if __name__ == '__main__':
    main()
