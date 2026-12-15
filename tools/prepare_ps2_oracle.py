#!/usr/bin/env python3
"""Restore the pinned private PS2 analysis toolchain without system installation."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import urllib.error
import urllib.request

ROOT=Path(__file__).resolve().parents[1]

def digest(path):
    with path.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()

def download(row,path):
    if path.is_file() and path.stat().st_size==row['bytes'] and digest(path)==row['sha256']:return
    temporary=path.with_suffix(path.suffix+'.partial')
    urls=[row['url']]+([row['api_url']] if row.get('api_url') else [])
    for index,url in enumerate(urls):
        request=urllib.request.Request(url,headers={'User-Agent':'Alpha-Anthology-Toolchain','Accept':'application/octet-stream'})
        try:
            with urllib.request.urlopen(request,timeout=60) as source,temporary.open('wb') as out:
                while block:=source.read(1024*1024):out.write(block)
            break
        except urllib.error.HTTPError:
            if index+1==len(urls):raise
    if temporary.stat().st_size!=row['bytes'] or digest(temporary)!=row['sha256']:
        raise ValueError('Pinned toolchain download differs: '+path.name)
    temporary.replace(path)

def verify(work,manifest):
    for relative,expected in manifest['installed_files'].items():
        path=work/relative
        if not path.is_file() or digest(path)!=expected:raise ValueError('Private toolchain differs: '+relative)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--runtime',type=Path,required=True)
    p.add_argument('--verify-existing',action='store_true')
    a=p.parse_args();work=a.runtime.resolve()
    manifest=json.loads((ROOT/'evidence/ps2_oracle_toolchain.json').read_text())
    if not a.verify_existing:
        work.mkdir(parents=True,exist_ok=True)
        image=work/manifest['pcsx2']['filename'];download(manifest['pcsx2'],image);image.chmod(0o700)
        if not (work/'squashfs-root/usr/bin/pcsx2-qt').is_file():
            subprocess.run([str(image),'--appimage-extract'],cwd=work,stdout=subprocess.DEVNULL,check=True)
        cache=work/'packages';cache.mkdir(exist_ok=True)
        for row in manifest['packages']:
            path=cache/Path(row['url']).name;download(row,path)
            subprocess.run(['dpkg-deb','-x',str(path),str(work/'sysroot')],check=True)
        subprocess.run(['cc','-shared','-fPIC','-O2',str(ROOT/'tools/ps2_pine_tcp.c'),'-ldl','-o',str(work/'pine_tcp.so')],check=True)
    verify(work,manifest)
    print('Pinned PCSX2, Xvfb and input-tool fingerprints verified in the private runtime.')
    if not (work/'data/PCSX2/inis/PCSX2.ini').is_file():
        print('Initialize private defaults with pcsx2-qt -datapath <runtime>/data -testconfig before launching the oracle.')

if __name__=='__main__':main()
