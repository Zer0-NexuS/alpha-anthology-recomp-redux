#!/usr/bin/env python3
"""Restore the pinned private Flycast reference executable, not a release backend."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import shutil
import urllib.request

ROOT=Path(__file__).resolve().parents[1]

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--runtime',type=Path,default=Path('/tmp/alpha-naomi-oracle'))
    a=p.parse_args();work=a.runtime.resolve();work.mkdir(parents=True,exist_ok=True)
    row=json.loads((ROOT/'evidence/naomi_oracle_toolchain.json').read_text())
    image=work/Path(row['url']).name
    retained=ROOT/'cache/devtools/reference15'/image.name
    if not image.is_file()and retained.is_file():
        if hashlib.sha256(retained.read_bytes()).hexdigest()!=row['sha256']:
            raise ValueError('Retained original Flycast reference differs')
        shutil.copyfile(retained,image)
    if not image.is_file():
        pending=image.with_suffix('.partial')
        request=urllib.request.Request(row['url'],headers={'User-Agent':'Alpha-Anthology-Toolchain'})
        with urllib.request.urlopen(request,timeout=40) as source,pending.open('wb') as target:
            while data:=source.read(1<<20):target.write(data)
        pending.replace(image)
    if image.stat().st_size!=row['bytes'] or hashlib.sha256(image.read_bytes()).hexdigest()!=row['sha256']:
        raise ValueError('Pinned official Flycast AppImage differs')
    image.chmod(0o700)
    if not (work/'squashfs-root/usr/bin/flycast').is_file():
        subprocess.run([str(image),'--appimage-extract'],cwd=work,stdout=subprocess.DEVNULL,check=True)
    print('Pinned Flycast v2.7 reference runtime verified.')

if __name__=='__main__':main()
