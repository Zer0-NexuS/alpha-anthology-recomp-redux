#!/usr/bin/env python3
"""Build strict SH-2 AOT plus platform diagnostics; sound AOT remains separate."""
import concurrent.futures
import hashlib
import json
from pathlib import Path
import re
import subprocess

ROOT=Path(__file__).resolve().parents[1]
REF=ROOT/'third_party/SaturnRecomp'
OUT=Path('/tmp/alpha-saturn-native')
REFERENCE=Path('/tmp/alpha-saturn-reference')


def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()


def helpers():
    text=(REF/'runner/src/sh2_interp.c').read_text()
    result=['#include "saturn.h"\n#include "sh2_cache.h"\n#include "native_boot.h"\n#include <stdlib.h>\n#include <stdio.h>\n#include <string.h>\n#define R c->r\n']
    for name in ['diagnostic_read32','sh2_reset','cache_lru_way','cache_ifetch','ifetch','take_interrupt']:
        match=re.search(r'(?m)^[^\n;]*\b'+name+r'\([^;]*?\)\n\{',text)
        if not match:raise ValueError('Native helper anchor missing: '+name)
        end=text.index('\n}\n',match.end())+3
        helper=text[match.start():end]
        if name=='sh2_reset':helper=helper[:-2]+'    alpha_saturn_system_cpu_reset(c);\n}\n'
        result.append(helper+'\n')
    result.append((ROOT/'src/saturn/sh2_native_runtime.inc').read_text())
    return ''.join(result)


def main():
    generated=OUT/'generated';objects=OUT/'objects';objects.mkdir(parents=True,exist_ok=True)
    core=OUT/'native_core.c';core.write_text(helpers())
    includes=['-I'+str(p) for p in [generated,REFERENCE/'include',ROOT/'src/saturn',REF/'runner/include',
                                   REF/'external/sh2-recomp-core/common']]
    flags=['cc','-std=gnu11','-O2','-ffunction-sections','-fdata-sections',*includes]
    subprocess.run(flags+['-c',str(ROOT/'src/saturn/native_word_format.c'),
                          '-o',str(REFERENCE/'native_word_format.o')],check=True)
    source_files=[core,*sorted(generated.glob('aot_*.c')),generated/'registry.c']
    identity=digest(generated/'semantics.h')+digest(REFERENCE/'include/saturn.h')+digest(ROOT/'src/saturn/sh2_native_registry.h')
    def compile_one(source):
        obj=objects/(source.stem+'.o');stamp=obj.with_suffix('.sha256')
        fingerprint=hashlib.sha256((digest(source)+identity+str(flags)).encode()).hexdigest()
        if source==core:fingerprint=hashlib.sha256((fingerprint+digest(ROOT/'src/saturn/idle_wait.inc')+digest(ROOT/'src/saturn/main_idle_wait.inc')+digest(ROOT/'src/saturn/native_boot.h')).encode()).hexdigest()
        if not obj.exists() or not stamp.exists() or stamp.read_text()!=fingerprint:
            subprocess.run(flags+['-c',str(source),'-o',str(obj)],check=True)
            stamp.write_text(fingerprint)
        return obj
    compiled=[]
    with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
        futures=[pool.submit(compile_one,p) for p in source_files]
        for n,future in enumerate(futures,1):
            compiled.append(future.result())
            if n%16==0:print(f'Native objects {n}/{len(futures)}',flush=True)
    platform=[p for p in REFERENCE.glob('*.o') if p.name not in {'sh2_interp.o','sh2_decoder.o'}]
    harness=ROOT/'tests/saturn_boot_boundary.c'
    native=OUT/'native-boundary'
    subprocess.run(flags+['-DALPHA_NATIVE_SH2',str(harness),*map(str,compiled+platform),
        '-Wl,--gc-sections','-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),
        '-lm','-o',str(native)],check=True)
    reference=OUT/'reference-boundary'
    subprocess.run(flags+[str(harness),*map(str,REFERENCE.glob('*.o')),
        '-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-lm','-o',str(reference)],check=True)
    symbols=subprocess.run(['nm','-C',str(native)],capture_output=True,text=True,check=True).stdout
    for name in ['sh2_decode','sh2_match','decode_cached','sh2_step_impl','exec_one','FAST_SIMPLE']:
        if re.search(r'\b'+name+r'\b',symbols):raise ValueError('Unexpected CPU decoder symbol: '+name)
    report=dict(native_binary=str(native),sha256=digest(native),bytes=native.stat().st_size,
                sh2_decoder_absent=True,sound_cpu='Reference interpreter; static sound work pending',
                native_game_built=False,generated_manifest=json.loads((generated/'manifest.json').read_text()),
                native_helper_sha256=digest(core),parallel_compiler_workers=2)
    (ROOT/'evidence/saturn_native_build.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
