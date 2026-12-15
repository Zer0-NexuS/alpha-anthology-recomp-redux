#!/usr/bin/env python3
"""Emit fixed SH-2 instruction semantics from an exact image, without runtime decode.

This first compiler stage covers immutable instructions and delay slots. Platform
fetch/cache timing, interrupt scheduling and overlay activation remain separate
integration gates. The generated code cannot execute an unknown opcode/address.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[1]
REF=ROOT/'third_party/SaturnRecomp'


def semantics_header():
    text=(REF/'runner/src/sh2_interp.c').read_text()
    marker='static int exec_one(sh2 *c, const sh2_insn *i)\n{'
    start=text.index(marker)
    end=text.index('\n}\n',start)+3
    body=text[start:end].replace('static int exec_one(',
        'static inline __attribute__((always_inline)) int alpha_semantics(')
    return '''#pragma once
#include "saturn.h"
#include "sh2_isa.h"
#include <stdlib.h>
#include <stdio.h>
#define R c->r
#define T_BIT (c->sr & SR_T)
#define SET_T(x) do {if(x)c->sr|=SR_T;else c->sr&=~SR_T;}while(0)
static void fault(sh2 *c,const char *message){
    fprintf(stderr,"Native SH2 stop at %08x: %s\\n",c->pc,message);c->halted=1;
}
'''+body+'\n'


def decode(executable,records):
    data=''.join(f'0 {pc:08x} {op:04x} 0\n' for pc,op in records)
    r=subprocess.run([str(executable)],input=data,text=True,capture_output=True,check=True)
    return [json.loads(line) for line in r.stdout.splitlines()]


def initializer(i):
    return '{'+','.join(f'.{k}={i[k]}' for k in ('raw','op','flags','n','m','size','imm','disp','target'))+f',.addr={i["pc"]}'+'}'


def emit_instruction(i,slot=None):
    pc=i['pc'];name=f'alpha_sh2_{pc:08x}'
    if not i['valid']:raise ValueError(f'Invalid original opcode at {pc:08x}')
    lines=[f'int {name}(sh2 *c){{',f' const sh2_insn i={initializer(i)};', ' saturn *s=c->sys; (void)s;']
    if not i['flags']&1:
        lines += [f' c->pc={pc+2}u;', ' if(!alpha_semantics(c,&i))return 0;', ' ++c->cycles; return 1;','}']
        return name,'\n'.join(lines)+'\n'
    op=i['op_name'];target=None
    if op=='SH2_OP_TRAPA':
        lines += [' R[15]-=4;bus_w32(s,R[15],c->sr);',f' R[15]-=4;bus_w32(s,R[15],{pc+2}u);',
                  f' c->pc=bus_r32(s,c->vbr+{i["imm"]*4}u);c->cycles+=8;return 1;','}']
        return name,'\n'.join(lines)+'\n'
    if op in ('SH2_OP_BRA','SH2_OP_BSR','SH2_OP_BT','SH2_OP_BF','SH2_OP_BTS','SH2_OP_BFS'):
        target=f'{i["target"]}u'
    elif op in ('SH2_OP_JMP','SH2_OP_JSR'):target=f'R[{i["n"]}]'
    elif op in ('SH2_OP_BRAF','SH2_OP_BSRF'):target=f'{pc+4}u+R[{i["n"]}]'
    elif op=='SH2_OP_RTS':target='c->pr'
    elif op=='SH2_OP_RTE':
        lines += [' uint32_t target=bus_r32(s,R[15]);R[15]+=4;',
                  ' uint32_t new_sr=bus_r32(s,R[15]);R[15]+=4;']
    else:raise ValueError('Unsupported control flow: '+op)
    if target is not None:lines += [f' uint32_t target={target};']
    conditional=bool(i['flags']&2)
    if conditional:lines += [' int taken='+('!!T_BIT;' if op in ('SH2_OP_BT','SH2_OP_BTS') else '!T_BIT;')]
    else:lines += [' const int taken=1;']
    if not i['flags']&4:
        lines += [f' c->pc=taken?target:{pc+2}u;',' c->cycles+=taken?3:1;return 1;','}']
        return name,'\n'.join(lines)+'\n'
    if slot is None or not slot['valid'] or slot['flags']&1:
        raise ValueError(f'Unsupported/missing delay slot at {pc+2:08x}')
    if i['flags']&8:lines += [f' c->pr={pc+4}u;']
    lines += [f' const sh2_insn slot={initializer(slot)};',f' c->pc={pc+4}u;',
              ' if(!alpha_semantics(c,&slot))return 0;']
    if op=='SH2_OP_RTE':lines += [' c->sr=new_sr&SR_MASK;']
    lines += [f' c->pc=taken?target:{pc+4}u;',' c->cycles+=2;return 2;','}']
    return name,'\n'.join(lines)+'\n'


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--image',type=Path,required=True)
    p.add_argument('--base',type=lambda x:int(x,0),required=True)
    p.add_argument('--entries',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();data=a.image.read_bytes()
    if a.output.resolve().is_relative_to(REF):p.error('Generated code must stay outside upstream reference')
    entries=sorted(set(int(line.split('#')[0].strip(),0) for line in a.entries.read_text().splitlines() if line.split('#')[0].strip()))
    enumtext=(REF/'external/sh2-recomp-core/common/sh2_isa.h').read_text()
    enumtext=enumtext[enumtext.index('typedef enum {'):enumtext.index('} sh2_op;')]
    import re
    opnames=re.findall(r'\bSH2_OP_\w+\b',enumtext)
    records=[]
    for pc in entries:
        offset=pc-a.base
        if offset<0 or offset+2>len(data) or pc&1:raise ValueError(f'Entry outside source image: {pc:08x}')
        records.append((pc,int.from_bytes(data[offset:offset+2],'big')))
    ir=decode(Path('/tmp/alpha-saturn-reference/trace-ir'),records)
    needed=sorted({i['pc']+2 for i in ir if i['flags']&4})
    slots={}
    for pc in needed:
        offset=pc-a.base
        if offset+2>len(data):raise ValueError('Delay slot beyond image')
    slots={i['pc']:i for i in decode(Path('/tmp/alpha-saturn-reference/trace-ir'),
        [(pc,int.from_bytes(data[pc-a.base:pc-a.base+2],'big')) for pc in needed])}
    a.output.mkdir(parents=True,exist_ok=True)
    (a.output/'semantics.h').write_text(semantics_header())
    functions=[];chunk=[];chunks=[]
    for i in ir:
        i['op_name']=opnames[i['op']]
        name,code=emit_instruction(i,slots.get(i['pc']+2))
        functions.append(dict(pc=i['pc'],symbol=name,raw=i['raw']))
        chunk.append(code)
        if len(chunk)==128:
            chunks.append(chunk);chunk=[]
    if chunk:chunks.append(chunk)
    for n,codes in enumerate(chunks):(a.output/f'code_{n:04d}.c').write_text('#include "semantics.h"\n'+''.join(codes))
    header='#pragma once\n#include "saturn.h"\n'+''.join(f'int {f["symbol"]}(sh2 *);\n' for f in functions)
    (a.output/'generated.h').write_text(header)
    report=dict(image_sha256=hashlib.sha256(data).hexdigest(),base=a.base,functions=functions,
                chunks=len(chunks),runtime_decode=False,scope='Instruction semantics only; no cache/IRQ/overlay runtime acceptance')
    (a.output/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(dict(functions=len(functions),chunks=len(chunks),runtime_decode=False),indent=2))


if __name__=='__main__':main()
