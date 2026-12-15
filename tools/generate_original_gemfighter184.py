"""Compile Gem Fighter's original OPTION routines; no runtime source decoder."""
import hashlib
import json
from pathlib import Path
import struct
import sys
from verified_module import ROOT,load_module
import generate_original_options157 as compiler
from audit_gemfighter_native184 import BASE,LO,HI,SCHEDULER,SHA,CALLBACKS,CALLBACK_TABLE,fixed_target

sys.path.insert(0,str(ROOT/'third_party/hsfa/src/hsfa'))
import mips

OUT=ROOT/'cache/aot/native_options_gemfighter'
BOUNDARIES={0x41f924-BASE,0x41f9cc-BASE,0x41b114-BASE,0x41b118-BASE}
HELPER_BOUNDARIES={0x22569c-BASE,0x2256a4-BASE}
ADAPTER={0x41a440:(0x24100005,'c.put(16,8);'),
         0x41a444:(0x2a020006,'c.put(2,Context::signed64(c.get(16))<9);'),
         0x41a4c8:(0x24020005,'c.put(2,8);'),
         0x41a4ec:(0x2c410006,'c.put(1,c.get(2)<9);'),
         0x41a4f8:(0x3c030065,'c.put(3,0x1de0000u);'),
         0x41a4fc:(0x2463bd20,'c.put(3,0x1de2880u);')}

def scalar(x):
    address=BASE+x.va
    if address==0x41b114:
        assert x.w==0x0062001a
        return ('{const int64_t n=Context::signed64(Context::sign32(uint32_t(c.get(3))));'
                'const int64_t d=Context::signed64(Context::sign32(uint32_t(c.get(2))));'
                'if(!d)throw std::runtime_error("Invalid original Gem Fighter divisor");'
                'c.multiplyLow=Context::sign32(uint32_t(n/d));'
                'c.multiplyHigh=Context::sign32(uint32_t(n%d));}')
    if address==0x22569c:
        assert x.w==0xb8640036
        return ('{const uint32_t a=c.address(3,54),v=uint32_t(c.get(4));'
                'for(unsigned n=0;n<4-(a&3u);++n)c.store(a+n,v>>(8*n),1);}')
    if address==0x2256a0:
        assert x.w==0xa8640039
        return ('{const uint32_t a=c.address(3,57),v=uint32_t(c.get(4));'
                'const unsigned offset=a&3u;'
                'for(unsigned n=0;n<=offset;++n)c.store((a&~3u)+n,v>>(8*(3-offset+n)),1);}')
    return compiler.scalar(x)

def adapted(x):
    original=scalar(x);replace=ADAPTER.get(BASE+x.va)
    if replace is None:return original
    word,body=replace;assert x.w==word,hex(BASE+x.va)
    return f'if(c.load(0x1de0000u,1)){{{body}}}else{{{original}}}'

def main():
    path,data=load_module(536);assert hashlib.sha256(data).hexdigest()==SHA
    _,resident=load_module(203)
    assert struct.unpack_from('<2I',data,0x41b110-BASE)==(0x24020003,0x0062001a)
    OUT.mkdir(parents=True,exist_ok=True)
    ins=lambda at:mips.Ins(at,struct.unpack_from('<I',data,at)[0])
    imports=set();files=[];chunk=2048;fixed={}
    header=['#pragma once','#include "native_options/original_context.h"',
            'namespace alpha::native_options::gold {bool platform(Context&);}',
            'namespace alpha::native_options::gemfighter {','bool dispatch(Context&);']
    for n,lo in enumerate(range(LO,HI,chunk)):
        hi=min(HI,lo+chunk);name=f'unit{n}';header.append(f'bool {name}(Context&);')
        lines=['// Original e536 native OPTION, compiled offline; no source fetch.',
               '#include "original_gemfighter_menu.h"','namespace alpha::native_options::gemfighter {',
               f'bool {name}(Context&c){{switch(c.pc){{']
        lines.extend(f'case 0x{BASE+at:X}u:goto L{at:X};'for at in range(lo,hi,4));lines.append('default:return false;}')
        for at in range(lo,hi,4):
            x=ins(at);lines.append(f'L{at:X}:; // Original{BASE+at:08X} {x.w:08X} {x}')
            if at in BOUNDARIES:lines.append(f'if(c.pc!=0x{BASE+at:X}u){{c.pc=0x{BASE+at:X}u;return true;}}')
            lines.append(compiler.emit_branch(x,ins(at+4))if compiler.control(x)else adapted(x))
            if x.op in (2,3)and not LO<=x.tgt-BASE<HI:imports.add(x.tgt)
            target=fixed_target(ins,x)
            if target is not None:
                fixed[f'{BASE+at:X}']=f'{target:X}'
                if not LO<=target-BASE<HI:imports.add(target)
        lines.extend([f'c.pc=0x{BASE+hi:X}u;return true;','}','}'])
        p=OUT/f'original_gemfighter_{n:03}.cpp';p.write_text('\n'.join(lines)+'\n');files.append(p)
    end=struct.unpack_from('<I',data,12)[0]+0x40
    assert list(struct.unpack_from('<9I',data,CALLBACK_TABLE-BASE))==CALLBACKS
    seen=set();todo=[p-BASE for p in imports|set(CALLBACKS) if BASE+0x80<=p<BASE+end and p not in SCHEDULER]
    while todo:
        at=todo.pop()
        if at in seen or LO<=at<HI or not 0x80<=at<end:continue
        assert len(seen)<100000
        x=ins(at);seen.add(at)
        if x.op in (2,3):
            seen.add(at+4)
            if x.tgt not in SCHEDULER:todo.append(x.tgt-BASE)
            if x.op==3:todo.append(at+8)
        elif x.op==0 and x.fn in (8,9):
            seen.add(at+4)
            target=fixed_target(ins,x)
            if target is not None and target not in SCHEDULER:todo.append(target-BASE)
            if x.fn==9:todo.append(at+8)
        elif x.op in (1,4,5,6,7):seen.add(at+4);todo.extend([at+4+x.simm*4,at+8])
        else:todo.append(at+4)
    ranges=[];addresses=sorted(seen)
    for n,first in enumerate(range(0,len(addresses),512)):
        group=addresses[first:first+512];present=set(group);name=f'helper{n}';header.append(f'bool {name}(Context&);')
        ranges.append(f'if(c.pc>=0x{BASE+group[0]:X}u&&c.pc<=0x{BASE+group[-1]:X}u)return {name}(c);')
        lines=['// Own Gem Fighter direct helper graph. Unbound targets remain errors.',
               '#include "original_gemfighter_menu.h"','namespace alpha::native_options::gemfighter {',
               f'bool {name}(Context&c){{switch(c.pc){{']
        lines.extend(f'case 0x{BASE+at:X}u:goto L{at:X};'for at in group);lines.append('default:return false;}')
        for at in group:
            x=ins(at);lines.append(f'L{at:X}:; // Original{BASE+at:08X} {x.w:08X} {x}')
            if at in HELPER_BOUNDARIES:lines.append(f'if(c.pc!=0x{BASE+at:X}u){{c.pc=0x{BASE+at:X}u;return true;}}')
            lines.append(compiler.emit_branch(x,ins(at+4))if compiler.control(x)else scalar(x))
            if not compiler.control(x)and at+4 not in present:lines.append(f'c.pc=0x{BASE+at+4:X}u;return true;')
            if x.op in (2,3):imports.add(x.tgt)
            target=fixed_target(ins,x)
            if target is not None:imports.add(target);fixed[f'{BASE+at:X}']=f'{target:X}'
        lines.extend(['}','}']);p=OUT/f'original_gemfighter_helper_{n:03}.cpp';p.write_text('\n'.join(lines)+'\n');files.append(p)
    # Gem alone references original resident unlock-notification queries.
    # Compile their actual bodies rather than treating them as successful I/O.
    header.append('bool resident(Context&);')
    lines=['#include "original_gemfighter_menu.h"','namespace alpha::native_options::gemfighter {','bool resident(Context&c){switch(c.pc){']
    lines.extend(f'case 0x{at:X}u:goto R{at:X};'for at in range(0x1cb320,0x1cb530,4));lines.append('default:return false;}')
    for address in range(0x1cb320,0x1cb530,4):
        x=mips.Ins(address-BASE,struct.unpack_from('<I',resident,address-0x1c8000)[0]);delay=mips.Ins(address+4-BASE,struct.unpack_from('<I',resident,address+4-0x1c8000)[0])
        lines.append(f'R{address:X}:; // Original resident {x.w:08X} {x}')
        lines.append(compiler.emit_branch(x,delay)if compiler.control(x)else scalar(x))
    lines.extend(['c.pc=0x1cb530u;return true;','}','}']);p=OUT/'original_gemfighter_resident.cpp';p.write_text('\n'.join(lines)+'\n');files.append(p)
    header.append('}');p=OUT/'original_gemfighter_menu.h';p.write_text('\n'.join(header)+'\n');files.append(p)
    lines=['#include "original_gemfighter_menu.h"','namespace alpha::native_options::gemfighter {',
           f'bool dispatch(Context&c){{if(c.pc&3u)return false;if(c.pc<0x{BASE+LO:X}u||c.pc>=0x{BASE+HI:X}u){{',
           'if(resident(c)||gold::platform(c))return true;',*ranges,'return false;}',
           f'switch((c.pc-0x{BASE+LO:X}u)/{chunk}u){{']
    lines.extend(f'case {n}:return unit{n}(c);'for n in range((HI-LO+chunk-1)//chunk));lines.extend(['default:return false;}}','}'])
    p=OUT/'original_gemfighter_dispatch.cpp';p.write_text('\n'.join(lines)+'\n');files.append(p)
    sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
    record={'module':536,'source_sha256':sha(path),'resident_sha256':hashlib.sha256(resident).hexdigest(),
            'root':'41A180','main_words':(HI-LO)//4,'helper_words':len(seen),'resident_words':132,
            'runtime_instruction_fetch':False,'interpreter_fallback':False,'unbound_targets_are_errors':True,
            'sprite_callback_inventory_pending':False,'sprite_table':'42C050',
            'sprite_callbacks':[f'{p:X}'for p in CALLBACKS],'player_wiring':False,'runtime_verified':False,
            'source_fixed_indirect_targets':fixed,
            'own_DIV_constant':3,'own_unaligned_store_pair':['22569C','2256A0'],
            'private_exact_instruction_boundaries':['22569C','2256A4','41B114','41B118'],
            'all_access_sites':[f'{at:X}'for at in ADAPTER],'palette_boundaries':['41F924','41F9CC'],
            'external_services':[f'{p:X}'for p in sorted(imports)if p-BASE not in seen],
            'shared_emitter_sha256':sha(Path(compiler.__file__)),'generator_sha256':sha(Path(__file__)),
            'audit_sha256':sha(ROOT/'tools/audit_gemfighter_native184.py'),
            'outputs':{str(p.relative_to(ROOT)):sha(p)for p in files}}
    (ROOT/'reference/original_options_gemfighter184.json').write_text(json.dumps(record,indent=2)+'\n')
    print(json.dumps({k:v for k,v in record.items()if k!='outputs'},indent=2))

if __name__=='__main__':main()
