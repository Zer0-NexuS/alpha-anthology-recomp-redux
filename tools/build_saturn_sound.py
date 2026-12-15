#!/usr/bin/env python3
"""Build fixed sound instructions without linking the reference 68000 core."""
import concurrent.futures
import hashlib
import json
from pathlib import Path
import subprocess

from emit_saturn_sound import ROOT,SOURCE,extract

OUT=Path('/tmp/alpha-saturn-sound')

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    gen=OUT/'generated';objects=OUT/'objects';objects.mkdir(exist_ok=True)
    original=SOURCE.read_text();core=OUT/'native_sound_core.c'
    public='\n'.join(extract(original,'void '+signature) for signature in [
        'm68k_set_irq(m68k *m, int level, int vector)','m68k_reset(m68k *m, void *sys)'])
    core.write_text('#include "semantics.h"\n'+public+'\n'+(ROOT/'src/saturn/m68k_native_runtime.inc').read_text())
    flags=['cc','-std=gnu11','-O2','-ffunction-sections','-fdata-sections',
           '-I'+str(gen),'-I'+str(ROOT/'third_party/SaturnRecomp/runner/include'),'-I'+str(ROOT/'src/saturn')]
    identity=sha(gen/'semantics.h')+sha(ROOT/'src/saturn/m68k_native_registry.h')+str(flags)
    def compile_one(source):
        obj=objects/(source.stem+'.o');stamp=obj.with_suffix('.sha256')
        fingerprint=hashlib.sha256((sha(source)+identity).encode()).hexdigest()
        if not obj.exists() or not stamp.exists() or stamp.read_text()!=fingerprint:
            subprocess.run(flags+['-c',str(source),'-o',str(obj)],check=True);stamp.write_text(fingerprint)
        return obj
    sources=[core,*sorted(gen.glob('sound_*.c')),gen/'registry.c']
    with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
        futures=[pool.submit(compile_one,s) for s in sources]
        for n,f in enumerate(futures,1):
            f.result()
            if n%8==0:print(f'Static sound objects {n}/{len(futures)}',flush=True)
    report=dict(objects=len(sources),generated_manifest=json.loads((gen/'manifest.json').read_text()),
        reference_m68k_object_included=False,platform_linked=False,native_sound_verified=False)
    (ROOT/'evidence/saturn_static_sound_build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
