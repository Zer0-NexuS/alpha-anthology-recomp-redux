#!/usr/bin/env python3
"""Check first-run source selection using real files and an async dialog callback."""
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]

def main():
    sdk=ROOT/'cache/validation-sdk';exe=Path('/tmp/alpha-saturn-game-path-check')
    subprocess.run(['c++','-std=c++20','-O2','-pthread','-I'+str(sdk/'include'),'-I'+str(ROOT/'third_party/RecompHostKit/include'),str(ROOT/'tests/saturn_game_path.cpp'),str(ROOT/'third_party/RecompHostKit/src/input.cpp'),'-L'+str(sdk/'lib'),'-l:libSDL3.so.0','-Wl,-rpath,'+str(sdk/'lib'),'-o',str(exe)],check=True)
    with tempfile.TemporaryDirectory(prefix='saturn-path-') as work:
        output=subprocess.check_output([str(exe),work],text=True)
    report=json.loads(output);report['binary_sha256']=hashlib.sha256(exe.read_bytes()).hexdigest();report['windows_runtime_verified']=False
    (ROOT/'evidence/saturn_game_path_check.json').write_text(json.dumps(report,indent=2)+'\n');print(output)

if __name__=='__main__':main()
