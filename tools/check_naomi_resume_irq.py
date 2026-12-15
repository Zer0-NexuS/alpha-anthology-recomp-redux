#!/usr/bin/env python3
"""Compile an SH4 resume/IRQ regression and prove it catches the previous bug."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
from build_naomi_check import ROOT,RUNTIME,objects,run

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--work',type=Path,default=Path('/tmp/alpha-naomi-build'))
    args=p.parse_args();work=args.work.resolve();case=work/'resume_irq';case.mkdir(exist_ok=True)
    image=case/'program.bin'
    # ADD #-4,SP; MOV #7,R4; BRA continuation; NOP;
    # continuation: ADD #1,R4; ADD #4,SP; RTS; NOP.
    image.write_bytes(struct.pack('<8H',0x7ffc,0xe407,0xa000,0x0009,0x7401,0x7f04,0x000b,0x0009))
    translator=work/'dream-translate'
    run([translator,'discover','--image',image,'--base','0x8c010000','--no-sweep','--no-pointers',
         '--entry','0x8c010000','--out',case/'functions.json'],case/'discover.log')
    run([translator,'emit','--image',image,'--base','0x8c010000','--functions',case/'functions.json',
         '--no-fold','--out',case/'program.cpp','--header',case/'program.h'],case/'emit.log')
    common=[ROOT/'tests/naomi_resume_irq.cpp',RUNTIME/'src/sh4/abi_bare.cpp',
            RUNTIME/'src/sh4/fsca.cpp',RUNTIME/'src/fenv.cpp',RUNTIME/'src/mem/dc_memory.cpp']
    include=[RUNTIME/'include']
    shared=objects('g++',common,include,work/'objects',[])
    reports={}
    original=(case/'program.cpp').read_text()
    needle='c.pc = resume_pc ? resume_pc : 0x8c010000u;'
    if original.count(needle)!=1:raise RuntimeError('Unexpected generated regression layout')
    for name,source in [('fixed',original),('old_behavior',original.replace(needle,'c.pc = 0x8c010000u;'))]:
        path=case/(name+'.cpp');path.write_text(source)
        compiled=objects('g++',[path],include,work/'objects',[])
        exe=case/name;run(['g++',*shared,*compiled,'-o',exe],case/(name+'.link.log'))
        result=subprocess.run([exe],capture_output=True,text=True)
        reports[name]={'exit':result.returncode,'output':result.stdout+result.stderr}
    if reports['fixed']['exit']!=0 or reports['old_behavior']['exit']!=1:
        raise RuntimeError(reports)
    reports.update(status='passed',scope='compiled-code interrupt continuation; not whole-game acceptance',
                   translator_sha256=hashlib.sha256(translator.read_bytes()).hexdigest())
    (ROOT/'evidence/naomi_resume_irq_regression.json').write_text(json.dumps(reports,indent=2)+'\n')
    print(json.dumps(reports,indent=2))
if __name__=='__main__':main()
