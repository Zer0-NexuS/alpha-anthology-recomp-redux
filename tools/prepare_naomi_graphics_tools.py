#!/usr/bin/env python3
"""Private Vulkan/shader development tools; no system install or game packaging."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import urllib.request

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--work',type=Path,default=Path('/tmp/alpha-naomi-graphics'))
    a=p.parse_args();work=a.work.resolve();work.mkdir(parents=True,exist_ok=True)
    root=work/'sysroot';root.mkdir(exist_ok=True)
    manifest=json.loads(Path(__file__).with_name('naomi_graphics_toolchain.json').read_text())
    for row in manifest['packages']:
        marker=work/(row['name']+'.verified.json')
        if marker.exists() and json.loads(marker.read_text())==row:continue
        path=work/(row['name']+'.deb')
        if not path.exists():
            with urllib.request.urlopen(row['url'],timeout=60) as src,path.open('wb') as dst:
                shutil.copyfileobj(src,dst)
        with path.open('rb') as src:digest=hashlib.file_digest(src,'sha256').hexdigest()
        if path.stat().st_size!=row['bytes'] or digest!=row['sha256']:raise ValueError('Dependency identity differs')
        subprocess.run(['dpkg-deb','--extract',path,root],check=True)
        marker.write_text(json.dumps(row,indent=2)+'\n');path.unlink()
    print(root,flush=True)
if __name__=='__main__':main()
