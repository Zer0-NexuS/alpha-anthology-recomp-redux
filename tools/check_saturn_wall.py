#!/usr/bin/env python3
"""Replay real corner/wall inputs through the strict native CPU implementation."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import time

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reference', type=Path, default=Path('evidence/saturn_wall_reference.json'))
    parser.add_argument('--label', default='saturn_wall')
    args = parser.parse_args()
    if not re.fullmatch(r'[a-z0-9_]+', args.label):
        parser.error('Use a simple diagnostic label')
    manifest = ROOT / args.reference
    data = json.loads(manifest.read_text())
    executable = Path('/tmp/alpha-saturn-lab/native-lab')
    build = json.loads((ROOT / 'evidence/saturn_native_lab_build.json').read_text())
    if (build['generic_cpu_executor_linked'] or
            hashlib.sha256(executable.read_bytes()).hexdigest() != build['binary_sha256']):
        raise SystemExit('Build the current strict native lab first')
    env = os.environ.copy()
    for key in ['ALPHA_SATURN_CODE_TRACE', 'ALPHA_SATURN_CODE_WINDOWS',
                'ALPHA_SATURN_SOUND_FETCH_TRACE', 'ALPHA_SATURN_REFERENCE_VIEWPORT']:
        env.pop(key, None)
    env.update(ALPHA_SATURN_FAST_DATA='1', ALPHA_SATURN_LAB_WIDTH='512',
               ALPHA_SATURN_LAB_FEATURES='7')
    commands = []
    for case in data['cases']:
        case['sequence'] = str(ROOT / case['sequence'])
        case['native_prefix'] = '/tmp/alpha-saturn-roster/wall-native-' + case['name']
        commands.append(f"sequence {case['sequence']} {case['native_prefix']}\n")
    command = [str(executable), str(ROOT.parent / 'upload/Street Fighter Zero 3 (Japan).chd'),
               str(ROOT / 'cache/saturn/bios.bin'),
               str(ROOT / 'tests/saturn_zero3_two_player_inputs.txt'), '1850000000']
    started = time.monotonic()
    result = subprocess.run(command, cwd=ROOT, env=env,
                            input=''.join(commands) + 'quit\n', capture_output=True, text=True)
    (ROOT / ('evidence/' + args.label + '_native.log')).write_text(result.stdout + result.stderr)
    if result.returncode:
        raise SystemExit('Native corner replay stopped; see saturn_wall_native.log')
    pattern = (r'AUDIO (\{[^\n]+\})\s+RESULT ok=(\d+) prefix=([^\n]+)\s+'
               r'CHILD exit=(\d+)\s+PARENT (\{[^\n]+\})')
    records = list(re.finditer(pattern, result.stdout))
    if len(records) != len(data['cases']):
        raise SystemExit('Incomplete native corner results; retain diagnostics')
    working = Path('/tmp/alpha-saturn-roster') / (args.label + '_native_manifest.json')
    working.write_text(json.dumps(data, indent=2) + '\n')
    for case, match in zip(data['cases'], records):
        audio = json.loads(match[1])
        parent = json.loads(match[5])
        if (match[2] != '1' or match[4] != '0' or match[3] != case['native_prefix'] or
                parent['high_sha256'] != '23dc88f5c551556e2f79d15a5fde362f7da140b2995d3091035af562ef470f7c'):
            raise SystemExit('Native corner child stopped or modified the paused parent')
        subprocess.run(['python3', str(ROOT / 'tools/inspect_saturn_wall.py'),
                        '--manifest', str(working), '--name', case['name'],
                        '--prefix', case['native_prefix'], '--mode', 'native',
                        '--audio-frames', str(audio['frames']), '--audio-sha', audio['sha256']],
                       check=True)
    data = json.loads(working.read_text())
    for case in data['cases']:
        case['sequence'] = str(Path(case['sequence']).relative_to(ROOT))
    data.update(passed=True, native_pending=False, binary_sha256=build['binary_sha256'],
                elapsed_seconds=time.monotonic() - started, performance_benchmark=False,
                synthetic_state_pokes=False, shared_port_layout_policy=True,
                independent_original_instruction_semantics=True,
                all_character_wall_moves_verified=False, windows_runtime_verified=False)
    (ROOT / ('evidence/' + args.label + '_native.json')).write_text(json.dumps(data, indent=2) + '\n')
    print(json.dumps(dict(passed=True, cases=len(data['cases']),
                          seconds=data['elapsed_seconds'])), flush=True)


if __name__ == '__main__':
    main()
