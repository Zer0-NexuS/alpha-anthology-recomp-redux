"""Statically compile Gold's original PS2-native OPTION C routines.

There is no instruction decoder in generated/player code. Unsupported source
instructions stop generation. Platform calls remain explicit, unbound imports
until their native PC services are implemented and checked.
"""
import hashlib,json,struct,sys
from pathlib import Path
from verified_module import load_module,ROOT
sys.path.insert(0,str(ROOT/'third_party/hsfa/src/hsfa'))
import mips
BASE=0x1f0000
LO,HI=0x2c4330,0x2c9be0
OUT=ROOT/'cache/aot/native_options_gold'
BOUNDARIES={0x2c54f8,0x2c9768,0x2c9bd0}
ALL_ACCESS_AT=0x1de0000

def option_scalar(x):
    original=scalar(x)
    replacements={
        0x4b45f0:(0x24100005,'c.put(16,8);'),
        0x4b45f4:(0x2a020006,'c.put(2,Context::signed64(c.get(16))<9);'),
        0x4b4678:(0x24020005,'c.put(2,8);'),
        0x4b469c:(0x2c410006,'c.put(1,c.get(2)<9);'),
        0x4b46a8:(0x3c030078,'c.put(3,0x1de0000u);'),
    }
    replacement=replacements.get(BASE+x.va)
    if replacement is None:return original
    word,adapted=replacement
    assert x.w==word,hex(BASE+x.va)
    return f'if(c.load(0x{ALL_ACCESS_AT:X}u,1)){{{adapted}}}else{{{original}}}'

def scalar(x):
    s,t,d,shift,imm=x.rs,x.rt,x.rd,x.sa,x.simm
    g=lambda r:f'c.get({r})'
    put=lambda r,v:f'c.put({r},{v});'
    a=f'c.address({s},{imm})';u=x.imm
    if x.op==0:
        if x.fn==0:return put(d,f'Context::sign32(uint32_t({g(t)})<<{shift})')
        if x.fn==2:return put(d,f'Context::sign32(uint32_t({g(t)})>>{shift})')
        if x.fn==3:return put(d,f'uint64_t(Context::signed64(Context::sign32(uint32_t({g(t)})))>>{shift})')
        if x.fn==4:return put(d,f'Context::sign32(uint32_t({g(t)})<<({g(s)}&31))')
        if x.fn==6:return put(d,f'Context::sign32(uint32_t({g(t)})>>({g(s)}&31))')
        if x.fn==7:return put(d,f'uint64_t(Context::signed64(Context::sign32(uint32_t({g(t)})))>>({g(s)}&31))')
        if x.fn==0x21:return put(d,f'Context::sign32(uint32_t({g(s)}+{g(t)}))')
        if x.fn==0x23:return put(d,f'Context::sign32(uint32_t({g(s)}-{g(t)}))')
        if x.fn==0x2d:return put(d,f'{g(s)}+{g(t)}')
        if x.fn in[0x24,0x25,0x26,0x27]:
            op={0x24:'&',0x25:'|',0x26:'^',0x27:'|'}[x.fn];expr=f'({g(s)}{op}{g(t)})'
            return put(d,'~'+expr if x.fn==0x27 else expr)
        if x.fn==0x2a:return put(d,f'Context::signed64({g(s)})<Context::signed64({g(t)})')
        if x.fn==0x2b:return put(d,f'{g(s)}<{g(t)}')
        if x.fn==0x3c:return put(d,f'{g(t)}<<{shift+32}')
        if x.fn==0x3e:return put(d,f'{g(t)}>>{shift+32}')
        if x.fn==0x3f:return put(d,f'uint64_t(Context::signed64({g(t)})>>{shift+32})')
        if x.fn==0x38:return put(d,f'{g(t)}<<{shift}')
        if x.fn==0x3a:return put(d,f'{g(t)}>>{shift}')
        if x.fn==0x3b:return put(d,f'uint64_t(Context::signed64({g(t)})>>{shift})')
        if x.fn in[0x18,0x19]:
            product=(f'uint64_t(Context::signed64(Context::sign32(uint32_t({g(s)})))*Context::signed64(Context::sign32(uint32_t({g(t)}))))'
                     if x.fn==0x18 else f'uint64_t(uint32_t({g(s)}))*uint32_t({g(t)})')
            return '{const auto product='+product+';c.multiplyLow=Context::sign32(uint32_t(product));c.multiplyHigh=Context::sign32(uint32_t(product>>32));'+put(d,'c.multiplyLow')+'}'
        if x.fn==0x10:return put(d,'c.multiplyHigh')
        if x.fn==0x12:return put(d,'c.multiplyLow')
    if x.op==9:return put(t,f'Context::sign32(uint32_t({g(s)}+uint64_t(int64_t({imm}))))')
    if x.op==0xf:return put(t,f'Context::sign32(0x{u<<16:08x}u)')
    if x.op in[0xc,0xd,0xe]:return put(t,f'{g(s)}'+{0xc:'&',0xd:'|',0xe:'^'}[x.op]+f'{u}u')
    if x.op==0xa:return put(t,f'Context::signed64({g(s)})<int64_t({imm})')
    if x.op==0xb:return put(t,f'{g(s)}<uint64_t(int64_t({imm}))')
    if x.op in[0x20,0x21,0x23,0x24,0x25,0x37]:
        size={0x20:1,0x21:2,0x23:4,0x24:1,0x25:2,0x37:8}[x.op];v=f'c.load({a},{size})'
        if x.op in[0x20,0x21,0x23]:v=f'Context::sign{size*8}(uint{size*8}_t({v}))'
        return put(t,v)
    if x.op in[0x28,0x29,0x2b,0x3f]:return f'c.store({a},{g(t)},'+str({0x28:1,0x29:2,0x2b:4,0x3f:8}[x.op])+');'
    if x.op==0x1e:return f'c.loadQuad({t},{a});'
    if x.op==0x1f:return f'c.storeQuad({t},{a});'
    if x.op==0x31:return f'c.floatingBits[{t}]=uint32_t(c.load({a},4));'
    if x.op==0x39:return f'c.store({a},c.floatingBits[{t}],4);'
    if x.op==0x1c and x.fn==0x18:
        return '{const auto product=uint64_t(Context::signed64(Context::sign32(uint32_t('+g(s)+')))*Context::signed64(Context::sign32(uint32_t('+g(t)+'))));c.multiplyLow1=Context::sign32(uint32_t(product));c.multiplyHigh1=Context::sign32(uint32_t(product>>32));'+put(d,'c.multiplyLow1')+'}'
    raise ValueError(f'Uncompiled original menu instruction {x.w:08X} at {x.va+BASE:X}')

def control(x):return x.op in[1,2,3,4,5,6,7]or(x.op==0 and x.fn in[8,9])
def emit_branch(x,delay):
    pc=BASE+x.va;nextpc=pc+8;g=lambda r:f'c.get({r})'
    if control(delay):raise ValueError('Control instruction in original delay slot')
    link=''
    if x.op==0:
        dest=f'uint32_t({g(x.rs)})'
        if x.fn==9:link=f'c.put({x.rd},0x{nextpc:X}u);'
    elif x.op in[2,3]:
        dest=f'0x{((pc+4)&0xf0000000)|x.tgt:X}u'
        if x.op==3:link=f'c.put(31,0x{nextpc:X}u);'
    else:
        a,b=g(x.rs),g(x.rt)
        if x.op in[4,5]:cond=a+('=='if x.op==4 else'!=')+b
        elif x.op==6:cond=f'Context::signed64({a})<=0'
        elif x.op==7:cond=f'Context::signed64({a})>0'
        elif x.op==1 and x.rt in[0,1]:cond=f'Context::signed64({a})'+('<0'if x.rt==0 else'>=0')
        else:raise ValueError(f'Uncompiled original branch {x.w:08X}')
        dest=f'({cond})?0x{pc+4+x.simm*4:X}u:0x{nextpc:X}u'
    return '{const uint32_t destination='+dest+';'+link+scalar(delay)+'c.pc=destination;return true;}'

def main():
    path,b=load_module(526);assert hashlib.sha256(b).hexdigest()=='38946309c1a01b3ea0c63465c12e21fdec6a178dcd67e3a12e789f26b59c20c5'
    OUT.mkdir(exist_ok=True);xs={x.va:x for x in mips.decode(b,LO,HI+4)};imports=set();units=[]
    header='#pragma once\n#include "native_options/original_context.h"\nnamespace alpha::native_options::gold {\nbool dispatch(Context&);\n'
    chunk=512*4
    for n,lo in enumerate(range(LO,HI,chunk)):
        hi=min(HI,lo+chunk);name=f'unit{n}';header+=f'bool {name}(Context&);\n'
        lines=['// Generated from original e526 OPTION C; no runtime instruction decoding.','#include "original_menu.h"','namespace alpha::native_options::gold {',f'bool {name}(Context&c){{switch(c.pc){{']
        for at in range(lo,hi,4):lines.append(f'case 0x{at+BASE:X}u:goto L{at:X};')
        lines+=['default:return false;}']
        for at in range(lo,hi,4):
            x=xs[at];lines.append(f'L{at:X}:; // {at+BASE:08X} {x.w:08X} {x}')
            if at in BOUNDARIES:lines.append(f'if(c.pc!=0x{at+BASE:X}u){{c.pc=0x{at+BASE:X}u;return true;}}')
            lines.append(emit_branch(x,xs[at+4])if control(x)else option_scalar(x))
            if x.op in[2,3]and not LO<=x.tgt-BASE<HI:imports.add(x.tgt)
        lines+=[f'c.pc=0x{hi+BASE:X}u;return true;','}','}']
        target=OUT/f'original_{n:03}.cpp';target.write_text('\n'.join(lines)+'\n');units.append(target)
    # Compile original local helper bodies reached by the OPTION task too.
    # Scheduler and platform imports stay explicit native service boundaries.
    code_end=struct.unpack_from('<I',b,12)[0]
    all_xs={x.va:x for x in mips.decode(b,0x80,code_end)}
    # Original sprite-kind dispatch2BEE0C uses LUI4F/ADDIUCE00:
    # its signed low half selects4ECE00, not the names at4FCE00.
    sprite_callbacks=list(struct.unpack_from('<15I',b,0x4ece00-BASE))
    assert sprite_callbacks==[0x2bee40,0x2bf400,0x2bfab0,0x2c0160,0x2c0c00,
        0x2c16b0,0x2c16c0,0x2c1ab0,0x2c1eb0,0x2c2260,0x2c2a90,
        0x2c32c0,0x2c3670,0x2c3b10,0x2c4000]
    imports.update(sprite_callbacks)
    excluded={0x2001d0,0x2003a0,0x200620}
    seen=set();todo=[p-BASE for p in imports if BASE+0x80<=p<BASE+code_end and p not in excluded]
    while todo:
        at=todo.pop()
        if at in seen or LO<=at<HI or at not in all_xs:continue
        x=all_xs[at];seen.add(at)
        if x.op in[2,3]:
            seen.add(at+4)
            if x.tgt not in excluded:todo.append(x.tgt-BASE)
            if x.op==3:todo.append(at+8)
        elif x.op==0 and x.fn in[8,9]:
            seen.add(at+4)
            if x.fn==9:todo.append(at+8)
        elif x.op in[1,4,5,6,7]:seen.add(at+4);todo.extend([at+4+x.simm*4,at+8])
        else:todo.append(at+4)
    helper_dispatch=[]
    addresses=sorted(seen)
    for n,start in enumerate(range(0,len(addresses),512)):
        group=addresses[start:start+512];present=set(group);name=f'helper{n}'
        header+=f'bool {name}(Context&);\n'
        helper_dispatch.append(f'if(c.pc>=0x{BASE+group[0]:X}u&&c.pc<=0x{BASE+group[-1]:X}u)return {name}(c);')
        lines=['// Generated original local OPTION helper bodies; no decoder.','#include "original_menu.h"','namespace alpha::native_options::gold {',f'bool {name}(Context&c){{switch(c.pc){{']
        for at in group:lines.append(f'case 0x{at+BASE:X}u:goto L{at:X};')
        lines+=['default:return false;}']
        for at in group:
            x=all_xs[at];lines.append(f'L{at:X}:; // {at+BASE:08X} {x.w:08X} {x}')
            lines.append(emit_branch(x,all_xs[at+4])if control(x)else scalar(x))
            if not control(x)and at+4 not in present:lines.append(f'c.pc=0x{at+4+BASE:X}u;return true;')
            if x.op in[2,3]:imports.add(x.tgt)
        lines+=['}','}'];target=OUT/f'original_helper_{n:03}.cpp';target.write_text('\n'.join(lines)+'\n');units.append(target)
    imports={p for p in imports if p-BASE not in seen}
    elf=(ROOT/'cache/anthology/system/SLUS_213.17').read_bytes()
    resident=load_module(203)[1]
    assert hashlib.sha256(elf).hexdigest()=='45023320e27d6b1bfa2c1f4ebbb66aa93e5b9117650fe78d87667dbcfbf469be'
    platform_ranges=[(elf,0x100000-512,0x14b0e0,0x14b338),
                     (elf,0x100000-512,0x149ba0,0x149f6c),
                     (elf,0x100000-512,0x14ad50,0x14ae68),
                     (elf,0x100000-512,0x14b610,0x14b640),
                     (resident,0x1c8000,0x1cd540,0x1cd6ec),
                     (resident,0x1c8000,0x1cd8e0,0x1cd8f0)]
    lines=['// Fixed native compilation of original menu border/default services.',
           '#include "original_menu.h"','namespace alpha::native_options::gold {',
           'bool platform(Context&c){switch(c.pc){']
    for data,base,lo,hi in platform_ranges:
        for address in range(lo,hi,4):lines.append(f'case 0x{address:X}u:goto P{address:X};')
    lines+=['default:return false;}']
    for data,base,lo,hi in platform_ranges:
        for address in range(lo,hi,4):
            x=mips.Ins(address-BASE,struct.unpack_from('<I',data,address-base)[0])
            delay=mips.Ins(address+4-BASE,struct.unpack_from('<I',data,address+4-base)[0])
            lines.append(f'P{address:X}:; // Original {address:08X} {x.w:08X} {x}')
            lines.append(emit_branch(x,delay)if control(x)else scalar(x))
        lines.append(f'c.pc=0x{hi:X}u;return true;')
    lines+=['}','}']
    target=OUT/'original_system.cpp';target.write_text('\n'.join(lines)+'\n');units.append(target)
    header+='bool platform(Context&);\n}\n';(OUT/'original_menu.h').write_text(header)
    dispatch=['#include "original_menu.h"','namespace alpha::native_options::gold {','bool dispatch(Context&c){if(c.pc&3u)return false;if(c.pc<0x4B4330u||c.pc>=0x4B9BE0u){if(platform(c))return true;',*helper_dispatch,'return false;}switch((c.pc-0x4B4330u)/2048u){']
    for n in range((HI-LO+chunk-1)//chunk):dispatch.append(f'case {n}:return unit{n}(c);')
    dispatch+=['default:return false;}}','}'];target=OUT/'original_dispatch.cpp';target.write_text('\n'.join(dispatch)+'\n');units.append(target)
    sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
    record=dict(original_module_sha256=sha(path),original_task_runtime='4B4330',compiled_file_range=[f'{LO:X}',f'{HI:X}'],instructions=(HI-LO)//4,
                original_platform_imports=[f'{p:X}'for p in sorted(imports)],unbound_imports_are_errors=True,interpreter_fallback=False,runtime_instruction_fetch=False,
                native_menu_restored=False,original_helper_instructions=len(seen),original_sprite_callbacks=dict(table='4ECE00',targets=[f'{p:X}'for p in sprite_callbacks]),original_platform_instruction_ranges=[[f'{lo:X}',f'{hi:X}']for data,base,lo,hi in platform_ranges],semantic_block_boundaries=[f'{BASE+x:X}'for x in sorted(BOUNDARIES)],all_access_root_adapter=dict(flag=f'{ALL_ACCESS_AT:X}',source_sites=['4B45F0','4B45F4','4B4678','4B469C','4B46A8'],original_data_unmodified_on_disk=True),source_generator_sha256=sha(Path(__file__).resolve()),outputs={p.relative_to(ROOT).as_posix():sha(p)for p in units+[OUT/'original_menu.h']})
    (ROOT/'reference/original_options_gold157.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps({k:v for k,v in record.items()if k!='outputs'},indent=2))

if __name__=='__main__':main()
