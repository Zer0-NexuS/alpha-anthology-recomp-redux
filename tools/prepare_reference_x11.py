#!/usr/bin/env python3
"""Restore the pinned private reference display/input tools, without PCSX2."""
import concurrent.futures,hashlib,json,shutil,subprocess
from pathlib import Path
from prepare_ps2_oracle import ROOT,download

def main():
    work=Path('/tmp/alpha-ps2-oracle');cache=work/'packages';cache.mkdir(parents=True,exist_ok=True)
    rows=json.loads((ROOT/'evidence/ps2_oracle_toolchain.json').read_text())['packages']
    def one(row):
        path=cache/Path(row['url']).name
        retained=ROOT/'cache/devtools/reference15/x11'/path.name
        if not path.exists()and retained.exists():
            if hashlib.sha256(retained.read_bytes()).hexdigest()!=row['sha256']:
                raise ValueError('Retained private X11 tool differs')
            shutil.copyfile(retained,path)
        download(row,path)
        subprocess.run(['dpkg-deb','--extract',str(path),str(work/'sysroot')],check=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=4)as pool:list(pool.map(one,rows))
    print('Pinned private reference display and input tools restored.')
if __name__=='__main__':main()
