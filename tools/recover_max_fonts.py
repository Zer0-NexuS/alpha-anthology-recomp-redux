#!/usr/bin/env python3
"""Recover original system fonts from the updater already supplied on MAX's disc."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[1]
def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('data',type=Path)
    ap.add_argument('--tool',type=Path,required=True)
    ap.add_argument('--work',type=Path,default=ROOT/'build/max_updater_extract')
    ap.add_argument('--output',type=Path,default=ROOT/'cache/psp/fonts')
    ap.add_argument('--runtime',type=Path,default=ROOT/'build/runtime/max/files/flash/font')
    args=ap.parse_args();digest=hashlib.file_digest(args.data.open('rb'),'sha256').hexdigest()
    if digest!='005c57d90feb5c615eb92c079dc552f52b54c45c5b2e54e6c01f89e25b3785d4':raise ValueError('wrong disc updater')
    args.work.mkdir(parents=True,exist_ok=True)
    subprocess.run([str(args.tool.resolve()),'-O',str(args.work.resolve()),str(args.data.resolve())],check=True)
    source=args.work/'F0/font';args.output.mkdir(parents=True,exist_ok=True);args.runtime.mkdir(parents=True,exist_ok=True)
    manifest=dict(source='supplied MAX USA ISO /PSP_GAME/SYSDIR/UPDATE/DATA.BIN',updater_sha256=digest,
                  tool_commit='c156627db7634d395c380c0a9589130f603307fc',files=[])
    for path in sorted(source.glob('*.pgf')):
        data=path.read_bytes();(args.output/path.name).write_bytes(data);(args.runtime/path.name).write_bytes(data)
        manifest['files'].append(dict(name=path.name,bytes=len(data),sha256=hashlib.sha256(data).hexdigest(),pgf_bitmap_codec=data[4:8]==b'PGF0'))
    if sum(e['pgf_bitmap_codec'] for e in manifest['files'])!=18:raise ValueError('expected eighteen registered system PGFs')
    (args.output/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print('MAX original fonts: 18 standard PGF faces plus the original auxiliary shadow file.')
if __name__=='__main__':main()
