#!/usr/bin/env python3
"""Emit fixed 68000 instructions and operands from original sound compiler IR.

The reference's semantic templates receive literal opcodes and extension words;
the C compiler specializes them. There is no runtime opcode/operand decoder or
interpreter fallback. Each selected function is guarded by its complete bytes.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parents[1]
SOURCE=ROOT/'third_party/SaturnRecomp/runner/src/m68k.c'
INLINE='static inline __attribute__((always_inline)) '

def extract(text,signature):
    start=text.index(signature)
    return text[start:text.index('\n}\n',start)+3]

def semantics():
    original=SOURCE.read_text()
    start=original.index('static void step(m68k *m)\n{')
    prefix=original[:start]
    for name in ['m68k_set_irq(m68k *m, int level, int vector)','m68k_reset(m68k *m, void *sys)']:
        prefix=prefix.replace(extract(prefix,'void '+name),'')
    prefix=prefix.replace(extract(prefix,'static uint16_t fetch16(m68k *m)'),'''static uint16_t fetch16(m68k *m)
{
 if(t->next>=t->count || m->pc!=t->base+2*t->next){
  fprintf(stderr,"NATIVE_SOUND_STOP pc=%08x reason=compiled operand boundary\\n",m->pc);
  m->halted=1;t->failed=1;return 0;
 }
 uint16_t word=t->words[t->next++];m->pc+=2;return word;
}
''')
    prefix=prefix.replace(extract(prefix,'static uint32_t fetch32(m68k *m)'),'''static uint32_t fetch32(m68k *m)
{
 uint32_t high=fetch16(m);uint32_t low=fetch16(m);return (high<<16)|low;
}
''')
    body=extract(original,'static void step(m68k *m)\n{')
    body=body.replace('static void step(m68k *m)',
        INLINE+'void alpha_sound_semantics(m68k *m, alpha_sound_tape *t, uint16_t op)')
    body=body.replace('    uint16_t op;\n','').replace('    op = fetch16(m);','    m->pc += 2;t->next=1;')
    helpers=['fetch16','fetch32','brief_index','ea_addr','ea_read','ea_write','ea_rmw_addr','do_movem']
    for name in helpers:
        prefix=re.sub(r'\b'+name+r'\(m68k \*m(?=[,)])',name+'(m68k *m, alpha_sound_tape *t',prefix)
        prefix=re.sub(r'\b'+name+r'\(m(?=[,)])',name+'(m,t',prefix)
        body=re.sub(r'\b'+name+r'\(m(?=[,)])',name+'(m,t',body)
    # The original JSR implementation already uses a local named `t`.
    # Keep the compile-time operand tape outside every original local's scope.
    prefix=prefix.replace('alpha_sound_tape *t','alpha_sound_tape *alpha_tape_ctx').replace('t->','alpha_tape_ctx->').replace('(m,t','(m,alpha_tape_ctx')
    body=body.replace('alpha_sound_tape *t','alpha_sound_tape *alpha_tape_ctx').replace('t->','alpha_tape_ctx->').replace('(m,t','(m,alpha_tape_ctx')
    prefix=re.sub(r'(?m)^static (?=[a-zA-Z_][^\n;]*\([^\n]*\))',INLINE,prefix)
    tape='''#pragma once
#include <stdint.h>
typedef struct {
 uint16_t words[5];unsigned next,count;uint32_t base;int failed;
} alpha_sound_tape;
'''
    return tape+prefix+'\n'+body

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--ir',type=Path,default=ROOT/'cache/saturn/zero3/sound_ir.jsonl')
    p.add_argument('--output',type=Path,default=Path('/tmp/alpha-saturn-sound/generated'))
    p.add_argument('--entry-order',type=Path,help='Persistent append-only instruction order')
    a=p.parse_args();rows={}
    for line in a.ir.read_text().splitlines():
        row=json.loads(line);data=bytes.fromhex(row['bytes']);pc=row['pc']
        if pc&1 or not 0<=pc<0x80000 or not 2<=len(data)<=10 or len(data)&1:
            raise ValueError('Invalid fixed sound instruction window')
        if row['length']!=len(data):raise ValueError('Sound operand-length mismatch')
        rows[(pc,data)]=row
    if not rows:raise ValueError('No observed sound instructions')
    order_path=a.entry_order or a.ir.with_name(a.ir.stem+'_entry_order.txt')
    previous=[]
    if order_path.exists():
        previous=[(int(pc,16),bytes.fromhex(data)) for pc,data in
            (line.split() for line in order_path.read_text().splitlines())]
    if len(previous)!=len(set(previous)):raise ValueError('Duplicate prior sound entry')
    if any(key not in rows for key in previous):
        raise ValueError('Sound IR no longer contains previously compiled instruction versions')
    previous_set=set(previous)
    ordered=previous+sorted(key for key in rows if key not in previous_set)
    order_path.parent.mkdir(parents=True,exist_ok=True)
    order_path.write_text(''.join(f'{pc:08x} {data.hex()}\n' for pc,data in ordered))
    a.output.mkdir(parents=True,exist_ok=True)
    (a.output/'semantics.h').write_text(semantics())
    registry=[];declarations=[];chunks=[];chunk=[]
    for pc,data in ordered:
        words=[int.from_bytes(data[i:i+2],'big') for i in range(0,len(data),2)]
        digest=hashlib.sha256(data).hexdigest()[:16];name=f'alpha_sound_{pc:06x}_{digest}'
        literals=','.join(f'{w}u' for w in words)
        chunk.append(f'void {name}(m68k *m){{\n alpha_sound_tape t={{{{{literals}}},1,{len(words)},m->pc,0}};\n alpha_sound_semantics(m,&t,{words[0]}u);\n}}\n')
        declarations.append(f'extern void {name}(m68k *);\n')
        registry.append(f' {{{pc}u,{{{literals}}},{len(data)}u,{name}}},\n')
        if len(chunk)==64:chunks.append(chunk);chunk=[]
    if chunk:chunks.append(chunk)
    for n,parts in enumerate(chunks):
        (a.output/f'sound_{n:04d}.c').write_text('#include "semantics.h"\n'+''.join(parts))
    for path in a.output.glob('sound_*.c'):
        if int(path.stem.split('_')[1])>=len(chunks):path.unlink()
    (a.output/'registry.c').write_text('#include "m68k_native_registry.h"\n'+''.join(declarations)+
        'const alpha_sound_entry alpha_sound_entries[]={\n'+''.join(registry)+'};\n'+
        f'const unsigned alpha_sound_entry_count={len(rows)};\n')
    report=dict(instruction_versions=len(rows),chunks=len(chunks),source_ir_sha256=hashlib.sha256(a.ir.read_bytes()).hexdigest(),
        previous_entry_count=len(previous),added_entry_count=len(ordered)-len(previous),
        entry_order_sha256=hashlib.sha256(order_path.read_bytes()).hexdigest(),
        semantic_template_sha256=hashlib.sha256(SOURCE.read_bytes()).hexdigest(),
        runtime_cpu_decode=False,runtime_code_generation=False,unknown_entry_policy='Stop; no interpreter fallback',
        synthetic_verification_pending=True,real_sound_comparison_pending=True)
    (a.output/'manifest.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
