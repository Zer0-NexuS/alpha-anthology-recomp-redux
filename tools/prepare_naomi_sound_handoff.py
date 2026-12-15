#!/usr/bin/env python3
"""Restore the retained diagnostic reference; never fetch firmware or game data."""
import argparse
import hashlib
import json
from pathlib import Path
import zipfile

ROOT=Path(__file__).resolve().parents[1]

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args()
    report=json.loads((ROOT/'evidence/naomi_aica_handoff.json').read_text())
    archive=ROOT/'cache/oracle/naomi/exact-audio/reference.zip'
    if hashlib.sha256(archive.read_bytes()).hexdigest()!=report['archive_sha256']:
        raise ValueError('Original reference archive differs')
    output=args.output.resolve();output.mkdir(parents=True,exist_ok=True)
    with zipfile.ZipFile(archive) as z:
        expected=report['captures']
        if len(z.namelist())!=len(expected)+1 or set(z.namelist())!=set(expected)|{'manifest.json'}:
            raise ValueError('Reference member set differs')
        if json.loads(z.read('manifest.json'))!=expected:raise ValueError('Reference manifest differs')
        for name,row in expected.items():
            if Path(name).name!=name or name in ('.','..'):raise ValueError('Unsafe reference path')
            destination=output/name
            if destination.is_symlink():raise ValueError('Reference output must not be a symlink')
            data=z.read(name)
            if len(data)!=row['bytes'] or hashlib.sha256(data).hexdigest()!=row['sha256']:
                raise ValueError('Reference payload differs: '+name)
            if not destination.is_file() or destination.read_bytes()!=data:
                destination.write_bytes(data)
    print('Verified original handoff:',output/'entry.aica')
    print('Development fixture only; not a playable game or shipping save format.')

if __name__=='__main__':main()
