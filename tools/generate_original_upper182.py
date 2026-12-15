"""Statically compile Upper's own original native OPTION and sprite helpers.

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
from audit_upper_native182 import BASE,LO,HI,SCHEDULER,CALLBACK_TABLE

sys.path.insert(0,str(ROOT/'third_party/hsfa/src/hsfa'))
import mips

OUT=ROOT/'cache/aot/native_options_upper'
BOUNDARIES={at-BASE for at in(0x5f7990,0x5f79bc,0x5f7a8c,0x5f7ad4,0x5f7b08,
                            0x5f7b20,0x5f7d04,0x5f7da4,0x5f7e84,0x5f7edc,
                            0x5f7f2c,0x5f7f6c,0x5f7ffc)}
ALL_ACCESS=0x1de0000
ADAPTER={
    0x5f25a0:(0x24100005,'c.put(16,8);'),
    0x5f25a4:(0x2a020006,'c.put(2,Context::signed64(c.get(16))<9);'),
    0x5f2628:(0x24020005,'c.put(2,8);'),
    0x5f264c:(0x2c410006,'c.put(1,c.get(2)<9);'),
    0x5f2658:(0x3c03009a,'c.put(3,0x1de0000u);'),
    0x5f265c:(0x24630000,'c.put(3,0x1de2880u);'),
}

def scalar(x):
    # The only extra arithmetic instruction in this title's audited graph.
    # Its original predecessor loads divisor3 for the three-page Extra UI.
    # Use signed64 intermediates so INT32_MIN/-1 has no C++ signed overflow.
    if BASE+x.va==0x5f3354:
        assert x.w==0x0062001a
        return ('{const int64_t numerator=Context::signed64(Context::sign32(uint32_t(c.get(3))));'
                'const int64_t denominator=Context::signed64(Context::sign32(uint32_t(c.get(2))));'
                'if(!denominator)throw std::runtime_error("Invalid original Upper division outside source navigation");'
                'c.multiplyLow=Context::sign32(uint32_t(numerator/denominator));'
                'c.multiplyHigh=Context::sign32(uint32_t(numerator%denominator));}')
    return compiler.scalar(x)

def adapted(x):
    original=scalar(x);replacement=ADAPTER.get(BASE+x.va)
    if replacement is None:return original
    word,body=replacement
    assert x.w==word,hex(BASE+x.va)
    return f'if(c.load(0x{ALL_ACCESS:X}u,1)){{{body}}}else{{{original}}}'

def main():
    path,data=load_module(350)
    assert hashlib.sha256(data).hexdigest()=='da459df4a2fe73b4ad12253938ba10b0b1c4e8710a167566cb78423833491c8d'
    assert struct.unpack_from('<2I',data,0x5f3350-BASE)==(0x24020003,0x0062001a)
    OUT.mkdir(exist_ok=True)
    ins=lambda at:mips.Ins(at,struct.unpack_from('<I',data,at)[0])
    code_end=struct.unpack_from('<I',data,12)[0]+0x40
    imports=set();units=[];chunk=2048
    header=['#pragma once','#include "native_options/original_context.h"',
            'namespace alpha::native_options::gold {bool platform(Context&);}',
            'namespace alpha::native_options::upper {','bool dispatch(Context&);']
    for n,lo in enumerate(range(LO,HI,chunk)):
        hi=min(HI,lo+chunk);name=f'unit{n}';header.append(f'bool {name}(Context&);')
        lines=['// Original e350 native OPTION, statically compiled; no decoder.',
               '#include "original_upper_menu.h"','namespace alpha::native_options::upper {',
               f'bool {name}(Context&c){{switch(c.pc){{']
        lines.extend(f'case 0x{BASE+at:X}u:goto L{at:X};'for at in range(lo,hi,4))
        lines.append('default:return false;}')
        for at in range(lo,hi,4):
            x=ins(at);lines.append(f'L{at:X}:; // Original{at+BASE:08X} {x.w:08X} {x}')
            if at in BOUNDARIES:lines.append(f'if(c.pc!=0x{at+BASE:X}u){{c.pc=0x{at+BASE:X}u;return true;}}')
            lines.append(compiler.emit_branch(x,ins(at+4))if compiler.control(x)else adapted(x))
            if x.op in (2,3)and not LO<=x.tgt-BASE<HI:imports.add(x.tgt)
        lines.extend((f'c.pc=0x{BASE+hi:X}u;return true;','}','}'))
        p=OUT/f'original_upper_{n:03}.cpp';p.write_text('\n'.join(lines)+'\n');units.append(p)
    callbacks=sorted(set(struct.unpack_from('<32I',data,CALLBACK_TABLE-BASE))-{0});assert len(callbacks)==16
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
        lines=['// Original Upper local helpers and original sprite callbacks.',
               '#include "original_upper_menu.h"','namespace alpha::native_options::upper {',
               f'bool {name}(Context&c){{switch(c.pc){{']
        lines.extend(f'case 0x{at+BASE:X}u:goto L{at:X};'for at in group)
        lines.append('default:return false;}')
        for at in group:
            x=ins(at);lines.append(f'L{at:X}:; // Original{BASE+at:08X} {x.w:08X} {x}')
            lines.append(compiler.emit_branch(x,ins(at+4))if compiler.control(x)else scalar(x))
            if not compiler.control(x)and at+4 not in present:lines.append(f'c.pc=0x{at+4+BASE:X}u;return true;')
            if x.op in (2,3):imports.add(x.tgt)
        lines.extend(('}','}'));p=OUT/f'original_upper_helper_{n:03}.cpp';p.write_text('\n'.join(lines)+'\n');units.append(p)
    header.append('}');p=OUT/'original_upper_menu.h';p.write_text('\n'.join(header)+'\n');units.append(p)
    lines=['#include "original_upper_menu.h"','namespace alpha::native_options::upper {',
           f'bool dispatch(Context&c){{if(c.pc&3u)return false;if(c.pc<0x{BASE+LO:X}u||c.pc>=0x{BASE+HI:X}u){{',
           'if(gold::platform(c))return true;',*dispatch,'return false;}',
           f'switch((c.pc-0x{BASE+LO:X}u)/{chunk}u){{']
    lines.extend(f'case {n}:return unit{n}(c);'for n in range((HI-LO+chunk-1)//chunk))
    lines.extend(('default:return false;}}','}'));p=OUT/'original_upper_dispatch.cpp';p.write_text('\n'.join(lines)+'\n');units.append(p)
    sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
    record={'module':350,'source_sha256':sha(path),'root_task':'5F22E0',
            'main_instruction_count':(HI-LO)//4,'helper_instruction_count':len(seen),
            'sprite_callbacks':[f'{p:X}'for p in callbacks],'sprite_table':'614460',
            'external_imports':[f'{p:X}'for p in sorted(imports)if p-BASE not in seen],
            'all_access_adapter_sites':[f'{p:X}'for p in ADAPTER],
            'semantic_boundaries':[f'{BASE+p:X}'for p in sorted(BOUNDARIES)],
            'own_signed_DIV_site':'5F3354','original_constant_divisor':3,'zero_divisor_source_unreachable_guard':True,
            'runtime_instruction_fetch':False,'interpreter_fallback':False,
            'player_wiring':False,'compiler_source_sha256':sha(Path(compiler.__file__)),
            'audit_source_sha256':sha(ROOT/'tools/audit_upper_native182.py'),
            'text_end_offset_includes_header':code_end,
            'generator_sha256':sha(Path(__file__)),'outputs':{str(p.relative_to(ROOT)):sha(p)for p in units}}
    (ROOT/'reference/original_options_upper182.json').write_text(json.dumps(record,indent=2)+'\n')
    print(json.dumps({k:v for k,v in record.items()if k!='outputs'},indent=2))

if __name__=='__main__':main()
