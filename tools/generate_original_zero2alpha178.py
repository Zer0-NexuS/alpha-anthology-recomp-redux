"""Statically compile Zero2Alpha's own original native OPTION and sprite helpers.

The proven instruction emitter is shared with Gold. No decoder, source fetch,
or interpreter fallback is emitted into the player.
"""
import hashlib
import json
from pathlib import Path
import struct
import sys

from verified_module import ROOT,load_module
import generate_original_options157 as compiler
from audit_zero2alpha_native178 import BASE,LO,HI,SCHEDULER

sys.path.insert(0,str(ROOT/'third_party/hsfa/src/hsfa'))
import mips

OUT=ROOT/'cache/aot/native_options_zero2alpha'
BOUNDARIES={0x4ec078-BASE,0x4f03a8-BASE,0x4f0810-BASE}
ALL_ACCESS=0x1de0000
ADAPTER={
    0x4eb170:(0x24100005,'c.put(16,8);'),
    0x4eb174:(0x2a020006,'c.put(2,Context::signed64(c.get(16))<9);'),
    0x4eb1f8:(0x24020005,'c.put(2,8);'),
    0x4eb21c:(0x2c410006,'c.put(1,c.get(2)<9);'),
    0x4eb228:(0x3c030078,'c.put(3,0x1de0000u);'),
    0x4eb22c:(0x2463cd60,'c.put(3,0x1de2880u);'),
}

def adapted(x):
    original=compiler.scalar(x);replacement=ADAPTER.get(BASE+x.va)
    if replacement is None:return original
    word,body=replacement
    assert x.w==word,hex(BASE+x.va)
    return f'if(c.load(0x{ALL_ACCESS:X}u,1)){{{body}}}else{{{original}}}'

def main():
    path,data=load_module(348)
    assert hashlib.sha256(data).hexdigest()=='7eeac4c77041f3498b0ab7aecef841978d3687cf1880456e5a95a3ce93121e54'
    OUT.mkdir(exist_ok=True)
    ins=lambda at:mips.Ins(at,struct.unpack_from('<I',data,at)[0])
    code_end=struct.unpack_from('<I',data,12)[0]
    imports=set();units=[];chunk=2048
    header=['#pragma once','#include "native_options/original_context.h"',
            'namespace alpha::native_options::gold {bool platform(Context&);}',
            'namespace alpha::native_options::zero2alpha {','bool dispatch(Context&);']
    for n,lo in enumerate(range(LO,HI,chunk)):
        hi=min(HI,lo+chunk);name=f'unit{n}';header.append(f'bool {name}(Context&);')
        lines=['// Original e348 native OPTION, statically compiled; no decoder.',
               '#include "original_zero2alpha_menu.h"','namespace alpha::native_options::zero2alpha {',
               f'bool {name}(Context&c){{switch(c.pc){{']
        lines.extend(f'case 0x{BASE+at:X}u:goto L{at:X};'for at in range(lo,hi,4))
        lines.append('default:return false;}')
        for at in range(lo,hi,4):
            x=ins(at);lines.append(f'L{at:X}:; // Original{at+BASE:08X} {x.w:08X} {x}')
            if at in BOUNDARIES:lines.append(f'if(c.pc!=0x{at+BASE:X}u){{c.pc=0x{at+BASE:X}u;return true;}}')
            lines.append(compiler.emit_branch(x,ins(at+4))if compiler.control(x)else adapted(x))
            if x.op in (2,3)and not LO<=x.tgt-BASE<HI:imports.add(x.tgt)
        lines.extend((f'c.pc=0x{BASE+hi:X}u;return true;','}','}'))
        p=OUT/f'original_zero2alpha_{n:03}.cpp';p.write_text('\n'.join(lines)+'\n');units.append(p)
    callbacks=list(struct.unpack_from('<15I',data,0x4ff790-BASE))
    assert callbacks==[0x2ea390,0x2ea950,0x2eb000,0x2eb6b0,0x2ec150,
                       0x2ecc00,0x2ecc10,0x2ed000,0x2ed400,0x2ed7b0,
                       0x2edfe0,0x2ee810,0x2eebc0,0x2ef060,0x2ef550]
    todo=[p-BASE for p in imports|set(callbacks)if BASE+0x80<=p<BASE+code_end and p not in SCHEDULER]
    seen=set()
    while todo:
        at=todo.pop()
        if at in seen or LO<=at<HI or not 0x80<=at<code_end:continue
        x=ins(at);seen.add(at)
        if x.op in (2,3):
            seen.add(at+4)
            if x.tgt not in SCHEDULER:todo.append(x.tgt-BASE)
            if x.op==3:todo.append(at+8)
        elif x.op==0 and x.fn in (8,9):
            seen.add(at+4)
            if x.fn==9:todo.append(at+8)
        elif x.op in (1,4,5,6,7):seen.add(at+4);todo.extend((at+4+x.simm*4,at+8))
        else:todo.append(at+4)
    dispatch=[];addresses=sorted(seen)
    for n,first in enumerate(range(0,len(addresses),512)):
        group=addresses[first:first+512];present=set(group);name=f'helper{n}';header.append(f'bool {name}(Context&);')
        dispatch.append(f'if(c.pc>=0x{BASE+group[0]:X}u&&c.pc<=0x{BASE+group[-1]:X}u)return {name}(c);')
        lines=['// Original Zero2Alpha local helpers and original sprite callbacks.',
               '#include "original_zero2alpha_menu.h"','namespace alpha::native_options::zero2alpha {',
               f'bool {name}(Context&c){{switch(c.pc){{']
        lines.extend(f'case 0x{at+BASE:X}u:goto L{at:X};'for at in group)
        lines.append('default:return false;}')
        for at in group:
            x=ins(at);lines.append(f'L{at:X}:; // Original{BASE+at:08X} {x.w:08X} {x}')
            lines.append(compiler.emit_branch(x,ins(at+4))if compiler.control(x)else compiler.scalar(x))
            if not compiler.control(x)and at+4 not in present:lines.append(f'c.pc=0x{at+4+BASE:X}u;return true;')
            if x.op in (2,3):imports.add(x.tgt)
        lines.extend(('}','}'));p=OUT/f'original_zero2alpha_helper_{n:03}.cpp';p.write_text('\n'.join(lines)+'\n');units.append(p)
    header.append('}');p=OUT/'original_zero2alpha_menu.h';p.write_text('\n'.join(header)+'\n');units.append(p)
    lines=['#include "original_zero2alpha_menu.h"','namespace alpha::native_options::zero2alpha {',
           f'bool dispatch(Context&c){{if(c.pc&3u)return false;if(c.pc<0x{BASE+LO:X}u||c.pc>=0x{BASE+HI:X}u){{',
           'if(gold::platform(c))return true;',*dispatch,'return false;}',
           f'switch((c.pc-0x{BASE+LO:X}u)/{chunk}u){{']
    lines.extend(f'case {n}:return unit{n}(c);'for n in range((HI-LO+chunk-1)//chunk))
    lines.extend(('default:return false;}}','}'));p=OUT/'original_zero2alpha_dispatch.cpp';p.write_text('\n'.join(lines)+'\n');units.append(p)
    sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
    record={'module':348,'source_sha256':sha(path),'root_task':'4EAEB0',
            'main_instruction_count':(HI-LO)//4,'helper_instruction_count':len(seen),
            'sprite_callbacks':[f'{p:X}'for p in callbacks],'sprite_table':'4FF790',
            'external_imports':[f'{p:X}'for p in sorted(imports)if p-BASE not in seen],
            'all_access_adapter_sites':[f'{p:X}'for p in ADAPTER],
            'semantic_boundaries':[f'{BASE+p:X}'for p in sorted(BOUNDARIES)],
            'runtime_instruction_fetch':False,'interpreter_fallback':False,
            'player_wiring':False,'compiler_source_sha256':sha(Path(compiler.__file__)),
            'audit_source_sha256':sha(ROOT/'tools/audit_zero2alpha_native178.py'),
            'generator_sha256':sha(Path(__file__)),'outputs':{str(p.relative_to(ROOT)):sha(p)for p in units}}
    (ROOT/'reference/original_options_zero2alpha178.json').write_text(json.dumps(record,indent=2)+'\n')
    print(json.dumps({k:v for k,v in record.items()if k!='outputs'},indent=2))

if __name__=='__main__':main()
