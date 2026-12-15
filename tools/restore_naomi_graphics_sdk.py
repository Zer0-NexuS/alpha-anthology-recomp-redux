#!/usr/bin/env python3
"""Recover a private, fingerprinted developer Vulkan SDK; never a player payload."""
import argparse, concurrent.futures, hashlib, json, lzma, subprocess, urllib.request
import shutil
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
MIRROR='https://deb.debian.org/debian/'
NAMES=['libvulkan-dev','glslc','libshaderc1','mesa-vulkan-drivers']

def fetch(url,path,expected=None):
    if not path.exists() or expected and hashlib.sha256(path.read_bytes()).hexdigest()!=expected:
        with urllib.request.urlopen(url,timeout=60) as response:path.write_bytes(response.read())
    digest=hashlib.sha256(path.read_bytes()).hexdigest()
    if expected and digest!=expected:raise ValueError('Developer SDK fingerprint mismatch: '+url)
    return digest

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--work',type=Path,default=Path('/tmp/alpha-naomi-graphics'))
    p.add_argument('--manifest',type=Path,default=ROOT/'evidence/naomi_graphics_sdk.json');a=p.parse_args()
    work=a.work.resolve();work.mkdir(parents=True,exist_ok=True);sdk=work/'sysroot';sdk.mkdir(exist_ok=True)
    if a.manifest.exists():record=json.loads(a.manifest.read_text())
    else:
        release=work/'InRelease';fetch(MIRROR+'dists/trixie/InRelease',release)
        index_name='main/binary-amd64/Packages.xz';expected=None;section=False
        for line in release.read_text().splitlines():
            if line=='SHA256:':section=True;continue
            if section and line and not line.startswith(' '):section=False
            fields=line.split()
            if section and len(fields)==3 and fields[2]==index_name:expected=fields[0]
        if not expected:raise ValueError('Official package index is absent from release checksums')
        index=work/'Packages.xz';fetch(MIRROR+'dists/trixie/'+index_name,index,expected)
        packages=[]
        for paragraph in lzma.decompress(index.read_bytes()).decode().split('\n\n'):
            fields=dict(line.split(': ',1) for line in paragraph.splitlines() if ': ' in line and not line.startswith(' '))
            if fields.get('Package') in NAMES:
                packages.append(dict(name=fields['Package'],version=fields['Version'],url=MIRROR+fields['Filename'],sha256=fields['SHA256']))
        if sorted(x['name'] for x in packages)!=sorted(NAMES):raise ValueError('Incomplete developer package set')
        record=dict(source=MIRROR+'dists/trixie/InRelease',index_sha256=expected,packages=packages,scope='Private developer shader/CPU Vulkan reference SDK, not shipped and not Windows hardware evidence.')
        a.manifest.write_text(json.dumps(record,indent=2)+'\n')
    def download(row):
        path=work/(row['name']+'.deb')
        retained=ROOT/'cache/devtools/reference15/graphics'/path.name
        if not path.exists()and retained.exists():
            if hashlib.sha256(retained.read_bytes()).hexdigest()!=row['sha256']:
                raise ValueError('Retained graphics SDK fingerprint differs')
            shutil.copyfile(retained,path)
        fetch(row['url'],path,row['sha256']);return path
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:archives=list(pool.map(download,record['packages']))
    for archive in archives:subprocess.run(['dpkg-deb','--extract',str(archive),str(sdk)],check=True)
    choices=list((sdk/'usr/share/vulkan/icd.d').glob('lvp*.json'))
    if not choices:raise ValueError('Developer CPU Vulkan driver descriptor is missing')
    icd=json.loads(choices[0].read_text());icd['ICD']['library_path']=str(sdk/'usr/lib/x86_64-linux-gnu/libvulkan_lvp.so')
    (sdk/'usr/share/vulkan/icd.d/lvp_icd.json').write_text(json.dumps(icd,indent=2)+'\n')
    print(json.dumps(dict(sysroot=str(sdk),packages=[(r['name'],r['version']) for r in record['packages']],fingerprints_verified=True)))

if __name__=='__main__':main()
