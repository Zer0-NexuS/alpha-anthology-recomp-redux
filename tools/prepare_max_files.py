#!/usr/bin/env python3
"""Restore exact MAX runtime files from the verified ISO, without PAC duplicates."""
import argparse
import hashlib
import json
import subprocess
import sys
import shutil
from pathlib import Path,PurePosixPath

ROOT=Path(__file__).resolve().parents[1]
def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('iso',type=Path)
    ap.add_argument('--out',type=Path,default=ROOT/'build/runtime/max/files')
    args=ap.parse_args()
    if hashlib.file_digest(args.iso.open('rb'),'sha256').hexdigest()!='e962cca46c958535aab9cd5126070cab92bee1b79c83ed9eab98bc86bbcd919f':
        raise ValueError('wrong MAX USA ISO')
    manifest=json.loads((ROOT/'third_party/SFA3MAX_PSP_Mapping/reports/iso_files.json').read_text())
    count=0;total=0
    with args.iso.open('rb') as source:
        for item in manifest:
            if item['directory']:continue
            path=PurePosixPath(item['path'])
            if '..' in path.parts:raise ValueError('unsafe path')
            target=args.out/'disc'/str(path).lstrip('/')
            if target.exists() and target.stat().st_size==item['size'] and hashlib.file_digest(target.open('rb'),'sha256').hexdigest()==item['sha256']:
                count+=1;total+=item['size'];continue
            source.seek(item['lba']*2048);data=source.read(item['size'])
            if hashlib.sha256(data).hexdigest()!=item['sha256']:raise ValueError(item['path'])
            target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
            count+=1;total+=len(data)
    (args.out/'ms').mkdir(parents=True,exist_ok=True)
    image=ROOT/'cache/psp/max_image.bin'
    if hashlib.file_digest(image.open('rb'),'sha256').hexdigest()!='83ac6c65003e034502a392703ded5c5bc5995b55b7d56a2706b15cd270ec28f5':raise ValueError('wrong MAX native image cache')
    shutil.copyfile(image,args.out.parent/'image.bin')
    fonts=ROOT/'cache/psp/fonts'
    target_fonts=args.out/'flash/font';target_fonts.mkdir(parents=True,exist_ok=True)
    for font in fonts.glob('*.pgf'):shutil.copyfile(font,target_fonts/font.name)
    warning=args.out/'disc/PSP_GAME/USRDIR/usa/data/memory_u.pac'
    subprocess.run([sys.executable,str(ROOT/'tools/patch_max_warning.py'),'--source',str(warning),'--install'],check=True,stdout=subprocess.DEVNULL)
    print(json.dumps(dict(files=count,bytes=total,root=str(args.out),
        warning_patch_sha256=hashlib.file_digest(warning.open('rb'),'sha256').hexdigest())))
if __name__=='__main__':main()
