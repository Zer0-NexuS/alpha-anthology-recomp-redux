#!/usr/bin/env python3
"""Build and check the first strict, statically emitted SH-2 instruction path."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[1]
OUT=Path('/tmp/alpha-saturn-aot-check')


def main():
    OUT.mkdir(exist_ok=True)
    words=[0xe001,0xe1ff,0x301c,0x7001,0x4010,0x8901,0xe205,0x0009,
           0xe303,0xa002,0x7301,0xe300,0x0009,0x000b,0x0009]
    image=OUT/'synthetic.bin';image.write_bytes(struct.pack('>'+'H'*len(words),*words))
    entries=OUT/'entries.txt';entries.write_text(''.join(f'{0x06004000+i*2:#x}\n' for i in range(len(words))))
    generated=OUT/'generated'
    subprocess.run([sys.executable,str(ROOT/'tools/emit_saturn_sh2.py'),'--image',str(image),
                    '--base','0x06004000','--entries',str(entries),'--output',str(generated)],check=True)
    reference=Path('/tmp/alpha-saturn-reference')
    includes=['-I'+str(p) for p in [generated,reference/'include',ROOT/'third_party/SaturnRecomp/runner/include',
                  ROOT/'third_party/SaturnRecomp/external/sh2-recomp-core/common']]
    objects=[]
    for source in generated.glob('code_*.c'):
        obj=source.with_suffix('.o')
        subprocess.run(['cc','-std=gnu11','-O2',*includes,'-c',str(source),'-o',str(obj)],check=True)
        objects.append(obj)
    undefined=subprocess.run(['nm','-u',*map(str,objects)],capture_output=True,text=True,check=True).stdout
    forbidden=['sh2_decode','sh2_match','sh2_step','sh2_run','ifetch','exec_one']
    if any(name in undefined for name in forbidden):raise ValueError('Generated code references a CPU decoder')
    exe=OUT/'check'
    subprocess.run(['cc','-std=gnu11','-O2',*includes,str(ROOT/'tests/saturn_sh2_aot.c'),
                    *map(str,objects),*map(str,reference.glob('*.o')),'-L'+str(ROOT/'build/tools'),
                    '-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-lm','-o',str(exe)],check=True)
    run=subprocess.run([str(exe)],capture_output=True,text=True,check=True)
    report=json.loads(run.stdout)
    report.update(scope='Synthetic fixed-code architectural semantics and strict unknown-entry stop only',
                  generated_object_decoder_references=False,comparison_executable_contains_separate_reference=True,
                  code_sha256=hashlib.sha256((generated/'code_0000.c').read_bytes()).hexdigest(),
                  native_game_built=False,cache_interrupt_overlay_runtime_verified=False)
    (ROOT/'evidence/saturn_sh2_aot_check.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
