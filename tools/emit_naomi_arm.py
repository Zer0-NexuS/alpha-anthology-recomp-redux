#!/usr/bin/env python3
"""Select constant ARM operations from the pinned GPL semantic table at build time.

The preprocessor expands the original operation macros once. Only the chosen
operation and condition are emitted per original opcode: no runtime decoder,
opcode fetch or giant per-opcode C++ template instantiation is generated.
"""
import ast
from pathlib import Path
import re
import subprocess

CONDITIONS=['z_flag_','!z_flag_','c_flag_','!c_flag_','n_flag_','!n_flag_',
            'v_flag_','!v_flag_','c_flag_ && !z_flag_','!c_flag_ || z_flag_',
            'n_flag_ == v_flag_','n_flag_ != v_flag_',
            '!z_flag_ && (n_flag_ == v_flag_)','z_flag_ || (n_flag_ != v_flag_)',
            'true','false']

def constant(expression):
    def visit(n):
        if isinstance(n,ast.Constant) and type(n.value) is int:return n.value
        if isinstance(n,ast.BinOp) and isinstance(n.op,ast.Add):return visit(n.left)+visit(n.right)
        if isinstance(n,ast.BinOp) and isinstance(n.op,ast.Sub):return visit(n.left)-visit(n.right)
        raise ValueError('unsupported semantic-table case expression: '+expression)
    return visit(ast.parse(expression,mode='eval').body)

def operation_cases(expanded):
    match=re.search(r'switch\s*\(opcode_hash\)\s*\{',expanded)
    if not match:raise ValueError('pinned ARM semantic switch is missing')
    start=match.end();depth=1;labels=[];end=None
    # The pinned preprocessed body has no strings/comments; reject format drift.
    if '"' in expanded or "'" in expanded:raise ValueError('unexpected literal in ARM semantic table')
    for token in re.finditer(r'\bcase\s+([^:]+):|\bdefault\s*:|[{}]',expanded[start:]):
        value=token.group();at=start+token.start()
        if value=='{':depth+=1
        elif value=='}':
            depth-=1
            if depth==0:end=at;break
        elif depth==1:
            labels.append((None if value.startswith('default') else constant(token.group(1)),
                           start+token.end(),at))
    if end is None:raise ValueError('unclosed ARM semantic switch')
    cases={};default=None
    for i,(key,body_start,_) in enumerate(labels):
        body=''
        for j in range(i,len(labels)):
            stop=labels[j+1][2] if j+1<len(labels) else end
            body+=expanded[labels[j][1]:stop]
            if body.strip():break
        # Every selected operation must leave this outer switch. The pinned
        # source has no non-empty implicit fall-through groups.
        if not re.search(r'\bbreak\s*;[;\s]*$',body):
            raise ValueError(f'unhandled semantic-table fall-through {key}: {body[-180:]!r}')
        if key is None:default=body
        elif key in cases:raise ValueError('duplicate ARM semantic case')
        else:cases[key]=body
    if default is None:raise ValueError('missing ARM undefined-operation case')
    return cases,default

def emit_specializations(runtime,opcodes):
    glue=(runtime/'src/aica/arm7.cpp').read_text()
    prefix=glue[glue.index('#define reg r_'):glue.index('#ifndef DREAM_ARM7_NATIVE_ONLY\nvoid Arm7::step()')]
    source=prefix+'\n#define NO_OPCODE_READ\n#include "arm7_ops.inc"\n'
    expanded=subprocess.run(['g++','-E','-P','-x','c++','-I'+str(runtime/'src/aica'),'-'],
        input=source,text=True,capture_output=True,check=True).stdout
    cases,default=operation_cases(expanded)
    rows=[]
    for opcode in sorted(set(opcodes)):
        key=((opcode>>16)&0xff0)|((opcode>>4)&0xf)
        operation=re.sub(r'\bopcode\b',f'0x{opcode:08x}u',cases.get(key,default))
        rows.append(f'''template <> void Arm7::execute_native<0x{opcode:08x}u>() {{
    validate_native_opcode(r_[R15_ARM_NEXT].I,0x{opcode:08x}u);
    r_[R15_ARM_NEXT].I+=4;
    ++compiled_instructions;
    int& clockTicks=ticks_;
    clockTicks+=6;
    if ({CONDITIONS[opcode>>28]}) {{ switch(0) {{ case 0:
{operation}
    }} }}
}}
''')
    return '\n'.join(rows)
