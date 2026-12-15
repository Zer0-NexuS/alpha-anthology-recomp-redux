"""Run only a current content-verified private original Gem Fighter component."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys
from verified_module import ROOT
from build_cache_guard import verify_link

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--work',type=Path,default=ROOT/'build/original_gemfighter184_private')
    p.add_argument('--output',type=Path,required=True);a=p.parse_args()
    exe=a.work.resolve()/'original_gemfighter_probe184';receipt=verify_link(exe)
    out=a.output.resolve();out.mkdir(parents=True,exist_ok=False)
    files=[ROOT/name for name in ['cache/anthology/modules/X_0536.dec',
           'cache/menu/native-options/system.elf','cache/menu/native-options/resident.module',
           'cache/tests/gemfighter_palette_vectors184.bin','reference/original_options_gemfighter184.json']]
    digest=lambda:{str(q.relative_to(ROOT)):hashlib.sha256(q.read_bytes()).hexdigest()for q in files}
    before=digest();command=[str(exe),str(ROOT),str(out)]
    with(out/'Probe.log').open('w')as log:r=subprocess.run(command,cwd=ROOT,stdout=log,stderr=subprocess.STDOUT)
    same=before==digest()
    proof={'command':command,'artifact_sha256':receipt['artifact_sha256'],'artifact_bytes':exe.stat().st_size,
           'current_link_verified_before_run':True,'returncode':r.returncode,'passed':r.returncode==0 and same,
           'inputs_unchanged':same,'inputs':before,'private_native_component':True,'title_entry':False,
           'player_frontend_wiring':False,'actual_PCM':False,'Windows_runtime':False}
    (out/'Verification.json').write_text(json.dumps(proof,indent=2)+'\n')
    print((out/'Probe.log').read_text()[-6000:])
    if not same:raise ValueError('Original inputs changed during native probe')
    sys.exit(r.returncode)

if __name__=='__main__':main()
