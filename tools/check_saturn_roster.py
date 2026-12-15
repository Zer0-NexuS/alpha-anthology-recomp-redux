#!/usr/bin/env python3
"""Compare native navigation and roster fights from one original firmware boot."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import select
import subprocess
import time
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
OUT = Path('/tmp/alpha-saturn-roster')


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def local(path):
    path = Path(path)
    return path if path.is_absolute() else ROOT / path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--kind', choices=['both', 'navigation', 'fights'], default='both')
    parser.add_argument('--wide', action='store_true', help='Separate live 512x224 policy checks; not an original-state identity claim')
    args = parser.parse_args()
    if args.wide and args.kind != 'fights':
        parser.error('The wide policy pass uses --kind fights; normal navigation has its own identity pass')
    binary = Path('/tmp/alpha-saturn-lab/native-lab')
    build = json.loads((ROOT / 'evidence/saturn_native_lab_build.json').read_text())
    if sha(binary) != build['binary_sha256'] or build['generic_cpu_executor_linked']:
        raise SystemExit('Build the current strict native lab first')
    env = os.environ.copy()
    for key in ['ALPHA_SATURN_CODE_TRACE', 'ALPHA_SATURN_CODE_WINDOWS',
                'ALPHA_SATURN_SOUND_FETCH_TRACE']:
        env.pop(key, None)
    env.update(ALPHA_SATURN_FAST_DATA='1', ALPHA_SATURN_LAB_WIDTH='512' if args.wide else '384',
               ALPHA_SATURN_LAB_FEATURES='7' if args.wide else '0')
    command = [str(binary), str(ROOT.parent / 'upload/Street Fighter Zero 3 (Japan).chd'),
               str(ROOT / 'cache/saturn/bios.bin'),
               str(ROOT / 'tests/saturn_zero3_two_player_inputs.txt'), '1850000000']
    label = 'saturn_roster_wide' if args.wide else 'saturn_roster_native'
    log_path = ROOT / ('evidence/' + label + '.log')
    report_path = ROOT / ('evidence/' + label + '.json')
    report = dict(passed=False, binary_sha256=sha(binary), navigation=[], fights=[],
                  original_firmware_boot=True, generic_cpu_executor=False,
                  all_moves_verified=False, hidden_alternates_verified=False,
                  windows_runtime_verified=False, performance_benchmark=False,
                  original_state_identity_pass=not args.wide,
                  viewport_width=512 if args.wide else 384,
                  viewport_features=7 if args.wide else 0)
    process = subprocess.Popen(command, cwd=ROOT, env=env, stdin=subprocess.PIPE,
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                               text=True, bufsize=1)
    started = time.monotonic()
    with log_path.open('w') as log:
        pending = ''

        def read_until(predicate):
            nonlocal pending
            lines = []
            deadline = time.monotonic() + 600
            while time.monotonic() < deadline:
                if '\n' not in pending:
                    ready, _, _ = select.select([process.stdout], [], [],
                                                min(10, max(0, deadline - time.monotonic())))
                    if not ready:
                        continue
                    chunk = os.read(process.stdout.fileno(), 65536)
                    if not chunk:
                        raise RuntimeError('Native lab exited: ' + ''.join(lines[-8:]))
                    pending += chunk.decode('utf-8', errors='replace')
                    continue
                line, pending = pending.split('\n', 1)
                line += '\n'
                log.write(line)
                log.flush()
                lines.append(line)
                if predicate(line, lines):
                    return lines
            raise RuntimeError('Bounded native trial exceeded its wall-time budget')

        def records(lines, tag):
            return [json.loads(line[len(tag) + 1:]) for line in lines
                    if line.startswith(tag + ' {')]

        def trial(sequence, prefix, full=False):
            process.stdin.write(f"{'sequence' if full else 'probe'} {sequence} {prefix}\n")
            process.stdin.flush()
            lines = read_until(lambda line, rows: line.startswith('PARENT {'))
            if not any(line.startswith('RESULT ok=1 prefix=' + str(prefix)) for line in lines):
                raise RuntimeError('Native trial stopped: ' + str(prefix) + '; retain its full diagnostics')
            if not any(line.startswith('CHILD exit=0') for line in lines):
                raise RuntimeError('Native trial child failed')
            parent = records(lines, 'PARENT')[-1]
            if parent['high_sha256'] != initial['high_sha256']:
                raise RuntimeError('Trial modified its paused parent')
            audio = records(lines, 'AUDIO')[-1]
            status = json.loads(Path(str(prefix) + '.status.json').read_text())
            if (not status['capture_ok'] or status['halted'] or status['viewport']['fault'] or
                    not status['compiled_main'] or not status['compiled_sound']):
                raise RuntimeError('Native trial stopped or left strict compiled execution')
            return dict(status=status, audio_frames=audio['frames'], audio_sha256=audio['sha256'],
                        image_sha256=sha(Path(str(prefix) + '.png')),
                        source_image_sha256=sha(Path(str(prefix) + '.source.png')),
                        sequence_sha256=sha(sequence))

        def differences(actual, expected):
            result = [key for key in ['audio_frames', 'audio_sha256', 'image_sha256',
                                     'source_image_sha256', 'sequence_sha256']
                      if actual[key] != expected[key]]
            result += ['status.' + key for key in ['state_sha256', 'fields', 'cycles', 'main_pc']
                       if actual['status'][key] != expected['status'][key]]
            return result

        def wide_checks(row, case, prefix):
            policy = row['status']['viewport']
            errors = []
            if policy['width'] != 512 or policy['features'] != 7:
                errors.append('wrong viewport policy')
            if not all(policy['player_hits']) or not all(policy['player_adjusted']):
                errors.append('both live player-boundary sites were not exercised')
            if not all(policy['meter_components']) or not policy['meter_restored']:
                errors.append('both live meter origins were not exercised and restored')
            high = Path(str(prefix) + '.high.bin').read_bytes()
            styles = [high[base + 0x14e] for base in [0x5dbe4, 0x5dfec]]
            expected = [{'Z': 0, 'X': 255, 'V': 1}[case[key]] for key in ['p1_ism', 'p2_ism']]
            if styles != expected:
                errors.append('live ISM bytes differ from confirmed native selections')
            image = Image.open(str(prefix) + '.png').convert('RGB')
            if image.size != (512, 224):
                errors.append('wrong internal capture resolution')
            width, height = image.size
            pixels = image.load()
            black_rows = [y for y in range(height)
                          if all(max(pixels[x, y]) <= 5 for x in range(width))]
            black_columns = [x for x in range(width)
                             if all(max(pixels[x, y]) <= 5 for y in range(height))]
            if black_rows:
                errors.append('full-width black rows require visual review')
            leading = 0
            while leading in black_columns:
                leading += 1
            trailing = 0
            while width - 1 - trailing in black_columns:
                trailing += 1
            if leading > 2 or trailing > 2:
                errors.append('full-height side bands require visual review')
            row['wide_checks'] = dict(live_ism_bytes=styles, expected_ism_bytes=expected,
                                       full_width_black_rows=black_rows,
                                       leading_black_columns=leading,
                                       trailing_black_columns=trailing,
                                       original_state_identity_claimed=False)
            reference = case.get('reference_wide')
            row['wide_checks']['port_policy_reference_identity_checked'] = reference is not None
            if reference is not None:
                errors += ['port_policy_reference.' + key for key in differences(row, reference)]
                if row['status']['viewport'] != reference['status']['viewport']:
                    errors.append('port_policy_reference.viewport')
            return errors

        try:
            initial = records(read_until(lambda line, rows: line.startswith('READY {')), 'READY')[-1]
            expected_parent = '38dede216159314d8fbaadf0ab943c102a3d30f8b0a44a9cc1282c08dd921b08'
            if (not args.wide and initial['high_sha256'] != expected_parent) or initial['halted']:
                raise RuntimeError('Native boot does not match the original paused selection')
            report['initial'] = initial
            print('Native wide port-policy boot reached selection' if args.wide else
                  'Native original-boot selection matched', flush=True)
            if args.kind in ['both', 'navigation']:
                navigation = json.loads((ROOT / 'evidence/saturn_roster_navigation_reference.json').read_text())
                for case in navigation['cases']:
                    sequence = local(case['sequence'])
                    prefix = OUT / ('native-' + Path(sequence).stem)
                    row = trial(sequence, prefix, full=True)
                    row.update(key=case['key'], different_fields=differences(row, case['reference']))
                    row['passed'] = not row['different_fields']
                    report['navigation'].append(row)
                    report_path.write_text(json.dumps(report, indent=2) + '\n')
                    if not row['passed']:
                        raise RuntimeError('Navigation mismatch: ' + json.dumps(row['different_fields']))
                    for suffix in ['.high.bin', '.low.bin', '.cart.bin', '.render.bin']:
                        Path(str(prefix) + suffix).unlink()
                    print(f"Navigation {len(report['navigation'])}/{len(navigation['cases'])} matched", flush=True)
            if args.kind in ['both', 'fights']:
                suite = json.loads((ROOT / 'evidence/saturn_roster_reference.json').read_text())
                for case in suite['cases']:
                    sequence = local(case['sequence'])
                    prefix = OUT / (('wide-' if args.wide else 'native-') + Path(sequence).stem)
                    row = trial(sequence, prefix, full=args.wide)
                    row.update(name=case['name'], p1_ism=case['p1_ism'], p2_ism=case['p2_ism'],
                               different_fields=wide_checks(row, case, prefix) if args.wide else differences(row, case['reference']))
                    row['passed'] = not row['different_fields']
                    report['fights'].append(row)
                    report_path.write_text(json.dumps(report, indent=2) + '\n')
                    if not row['passed']:
                        raise RuntimeError('Fight mismatch: ' + case['name'] + ' ' + json.dumps(row['different_fields']))
                    if args.wide:
                        for suffix in ['.high.bin', '.low.bin', '.cart.bin', '.render.bin']:
                            Path(str(prefix) + suffix).unlink()
                    print(f"Fight {len(report['fights'])}/{len(suite['cases'])} {case['name']} matched", flush=True)
            report['passed'] = True
        except Exception as error:
            report['error'] = str(error)
            raise
        finally:
            report['elapsed_seconds'] = time.monotonic() - started
            report_path.write_text(json.dumps(report, indent=2) + '\n')
            if process.poll() is None:
                process.stdin.write('quit\n')
                process.stdin.flush()
                try:
                    process.wait(timeout=30)
                except subprocess.TimeoutExpired:
                    process.terminate()
                    process.wait(timeout=30)
    print(json.dumps(dict(passed=report['passed'], navigation=len(report['navigation']),
                          fights=len(report['fights']), seconds=report['elapsed_seconds'])), flush=True)


if __name__ == '__main__':
    main()
