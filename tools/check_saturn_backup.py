#!/usr/bin/env python3
"""Check atomic Saturn backup persistence and stability without guest execution."""
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
ROOT=Path(__file__).resolve().parents[1]
def main():
    with tempfile.TemporaryDirectory(prefix='alpha-saturn-save-') as temporary:
        root=Path(temporary);exe=root/'check'
        subprocess.run(['c++','-std=c++20','-O2','-Wall','-Wextra','-Werror','-I'+str(ROOT/'cache/validation-sdk/include'),
            str(ROOT/'tests/saturn_backup_store.cpp'),str(ROOT/'src/saturn/backup_store.cpp'),'-l:libsodium.so.23','-o',str(exe)],check=True)
        result=subprocess.run([str(exe),str(root/'saves')],capture_output=True,text=True,check=True)
        report=json.loads(result.stdout);report['source_sha256']={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in [ROOT/'src/saturn/backup_store.h',ROOT/'src/saturn/backup_store.cpp',ROOT/'tests/saturn_backup_store.cpp']}
        (ROOT/'evidence/saturn_backup_store.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
