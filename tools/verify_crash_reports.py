#!/usr/bin/env python3
"""Check real child-process logging, native failures and two-file rotation."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler', default='g++')
    args = p.parse_args()
    cases = [('ok', 0, 'EXIT_OK'), ('error', 0, 'missing original HYPER music fixture'),
             ('native-exit', 86, 'STRICT_NATIVE_MISSING pc=123456'),
             ('terminate', 71, 'crash-report exception fixture'), ('signal', 139, 'NATIVE_SIGNAL')]
    with tempfile.TemporaryDirectory(prefix='alpha-crash-check-') as folder:
        work = Path(folder)
        exe = work/'crash_check'
        subprocess.run([args.compiler, '-std=c++20', '-O1', str(ROOT/'tests/crash_report.cpp'),
                        '-o', str(exe)], check=True)
        logs = work/'logs'
        results = []
        for case, code, marker in cases:
            run = subprocess.run([str(exe), case], env=dict(os.environ, ALPHA_LOG_DIR=str(logs)),
                                 capture_output=True)
            text = (logs/'CrashReportCheck.log').read_text()
            if run.returncode != code or marker not in text or 'game=hyper' not in text:
                raise ValueError(f'{case}: incorrect termination/log: {run.returncode}: {text}')
            if case != 'ok' and 'guest_pc=00123456' not in text:
                raise ValueError(f'{case}: guest context was lost')
            results.append(dict(case=case, exit=run.returncode, context_and_marker=True))
        if not (logs/'CrashReportCheck-previous.log').is_file():
            raise ValueError('Previous report was not retained')
    report = dict(cases=results, rotation=True, windows_runtime_verified=False)
    (ROOT/'evidence/crash_report_checks.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
