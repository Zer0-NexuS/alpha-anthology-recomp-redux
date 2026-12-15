#!/usr/bin/env python3
"""Observe and statically compile a bounded original AICA sound-driver path.

The source semantic table is specialized with constant opcodes ahead of time.
Native-only objects contain neither the instruction fetcher nor decoder. This
isolated compiler check is not game integration or original hardware acceptance.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
from build_naomi_check import ROOT,RUNTIME,DREAM,objects,run,runtime_sources
from emit_naomi_arm import emit_specializations

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--image',type=Path,required=True)
    parser.add_argument('--work',type=Path,required=True)
    parser.add_argument('--samples',type=int,default=1024)
    parser.add_argument('--phase',choices=['trace','differential','native'],required=True)
    parser.add_argument('--entry-state',type=Path,help='Pinned original ARM-interpreter entry .aica state')
    parser.add_argument('--expected-state',type=Path,help='Independent original state after isolated sample interval')
    args=parser.parse_args()
    data=args.image.read_bytes()
    if len(data)!=0x40000:parser.error('expected an observed 256 KiB sound-driver snapshot')
    if not 0<args.samples<=100000:parser.error('sample count must be 1..100000')
    work=args.work.resolve();work.mkdir(parents=True,exist_ok=True)
    state_identity=None
    if bool(args.entry_state)!=bool(args.expected_state):parser.error('both original states are required')
    if args.entry_state:
        meta=json.loads(args.entry_state.with_suffix('.json').read_text())
        if meta.get('arm_backend')!='interpreter':raise ValueError('an original ARM-interpreter capture is required')
        if args.entry_state.with_suffix('.aram').read_bytes()[:0x40000]!=data:
            raise ValueError('driver image differs from original entry ARAM')
        state_identity=hashlib.sha256(args.entry_state.read_bytes()).hexdigest()
    sources=[ROOT/'tests/naomi_arm_driver.cpp',*runtime_sources(),
             *[RUNTIME/'src/aica'/s for s in ['aica.cpp','arm7.cpp','mixer.cpp']]]
    include=[RUNTIME/'include',ROOT/'src/naomi',RUNTIME/'src/aica',work]
    flags=[];trace=work/'trace.json'
    if args.phase!='trace':
        observation=json.loads((work/'trace_report.json').read_text())
        if observation['image_sha256']!=hashlib.sha256(data).hexdigest() or observation['samples']<args.samples:
            raise ValueError('trace must match this image and cover the requested sample interval')
        if observation.get('entry_state_sha256')!=state_identity:
            raise ValueError('trace initial AICA state differs')
        rows=json.loads(trace.read_text())
        cases=[];opcodes=[]
        for pc,opcode in rows.items():
            pc=int(pc,0);opcode=int(opcode,0)
            if pc&3 or pc+4>len(data) or int.from_bytes(data[pc:pc+4],'little')!=opcode:
                raise ValueError(f'observed code differs from source snapshot at {pc:08x}')
            cases.append(f'case 0x{pc:08x}u: a.execute_native<0x{opcode:08x}u>(); return;')
            opcodes.append(opcode)
        header='#pragma once\n#include "dream/runtime/aica/arm7.h"\nnamespace alpha::naomi { void arm_driver(dream::aica::Arm7&); }\n'
        source='''#include "arm_driver.h"
#include "arm7_native_ops.h"
#include <stdexcept>
namespace dream::aica {
'''+emit_specializations(RUNTIME,opcodes)+'''
}
namespace alpha::naomi { void arm_driver(dream::aica::Arm7& a) {
switch(a.next_pc()) {
'''+ '\n'.join(cases)+'''
default: throw std::runtime_error("missing compiled ARM target");
}}}
'''
        for name,text in [('arm_driver.h',header),('arm_driver.cpp',source)]:
            path=work/name
            if not path.exists() or path.read_text()!=text:path.write_text(text)
        sources.append(work/'arm_driver.cpp');flags.append('-DALPHA_ARM_AOT=1')
        if args.phase=='native':flags.append('-DDREAM_ARM7_NATIVE_ONLY=1')
    objs=objects('g++',sources,include,work/'objects',flags)
    executable=work/('arm_'+args.phase)
    run(['g++',*objs,'-o',executable],work/(args.phase+'_link.log'))
    state_args=[str(args.entry_state.resolve()),str(args.expected_state.resolve())] if args.entry_state else []
    result=subprocess.run([str(executable),str(args.image.resolve()),str(trace),str(args.samples),*state_args],
                          stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    log=work/(args.phase+'.log');log.write_bytes(result.stdout)
    print(result.stdout.decode(errors='replace'))
    if result.returncode:raise SystemExit(result.returncode)
    if args.phase=='native':
        symbols=subprocess.check_output(['nm','-C',str(executable)],text=True)
        if re.search(r'Arm7::(?:step\(\)|fetch\()',symbols):
            raise RuntimeError('native-only binary contains ARM fetch/decode code')
        if 'interpreted=0 ' not in result.stdout.decode():raise RuntimeError('native execution used a decoder')
        print('Verified: no ARM instruction fetcher/decoder symbols and zero interpreted instructions.')
    report=dict(phase=args.phase,image_sha256=hashlib.sha256(data).hexdigest(),samples=args.samples,
                entry_state_sha256=state_identity,original_reference_compared=bool(state_identity),
                summary=result.stdout.decode().strip(),scope='isolated sound-driver path, not native game integration')
    if args.phase!='trace':
        report.update(compiled_locations=len(rows),compiled_unique_opcodes=len(set(opcodes)),
                      changed_code_rejected=True,missing_target_rejected=True,
                      native_executor_required=args.phase=='native',
                      decoder_and_fetch_absent=args.phase=='native')
    (work/(args.phase+'_report.json')).write_text(json.dumps(report,indent=2)+'\n')

if __name__=='__main__':main()
