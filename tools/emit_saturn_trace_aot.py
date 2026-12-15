#!/usr/bin/env python3
"""Statically emit evidenced SH-2 PC/opcode versions with strict runtime selection.

Original bytes come from actual fetches or exact-image direct control flow. Runtime
selection checks a precompiled version, never decodes or generates CPU code.
PC-relative results retain the live cached/cache-through address alias.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re

from emit_saturn_sh2 import ROOT,REF,semantics_header

CULLING_POLICY=ROOT/'reference/saturn_viewport_culling.json'
CULLING_SITES={(row['pc'],row['word']) for row in json.loads(CULLING_POLICY.read_text())['sites']} if CULLING_POLICY.exists() else set()
PLAYER_POLICY=ROOT/'reference/saturn_player_bounds.json'
PLAYER_SITES={(row['pc'],row['word']):row['op_name'] for row in json.loads(PLAYER_POLICY.read_text())['sites']} if PLAYER_POLICY.exists() else {}
METER_POLICY=ROOT/'reference/saturn_meter_layout.json'
METER_SITES={(row['pc'],row['word']):row['op_name'] for row in json.loads(METER_POLICY.read_text())['sites']} if METER_POLICY.exists() else {}
LOADING_POLICY=ROOT/'reference/saturn_loading.json'
LOADING_SITES={(row['pc'],row['word']):row['op_name'] for row in json.loads(LOADING_POLICY.read_text())['screen_sites']} if LOADING_POLICY.exists() else {}
HOOKED_SITES=CULLING_SITES|PLAYER_SITES.keys()|METER_SITES.keys()|LOADING_SITES.keys()


def op_names():
    text=(REF/'external/sh2-recomp-core/common/sh2_isa.h').read_text()
    return re.findall(r'\bSH2_OP_\w+\b',text[text.index('typedef enum {'):text.index('} sh2_op;')])


def file_sha(path):
    digest=hashlib.sha256()
    with path.open('rb') as source:
        for block in iter(lambda:source.read(1024*1024),b''):digest.update(block)
    return digest.hexdigest()


def body_signature(i,names):
    # These are the only instructions whose generated semantics use target.
    # Keep its displacement (including longword alignment), never an absolute
    # address. Each body receives the actual live PC, including its bus alias.
    relative=names[i['op']] in {'SH2_OP_MOVW_PC','SH2_OP_MOVL_PC','SH2_OP_MOVA',
        'SH2_OP_BRA','SH2_OP_BSR','SH2_OP_BT','SH2_OP_BF','SH2_OP_BTS','SH2_OP_BFS'}
    physical=i['pc']&0x07ffffff
    hooked=(physical,i['raw']) in HOOKED_SITES
    return (*[i[k] for k in ('raw','op','flags','n','m','size','imm','disp')],
            (i['target']-i['pc'])&0xffffffff if relative else None,
            physical if hooked else None)


def init(i):
    fields=','.join(f'.{k}={i[k]}' for k in ('raw','op','flags','n','m','size','imm','disp'))
    delta=(i['target']-i['pc'])&0xffffffff
    return '{'+fields+f',.addr=pc,.target=pc+{delta}u'+'}'


def function(i,names):
    pc=i['pc'];word=i['raw'];op=names[i['op']]
    name=f'alpha_i_{pc:08x}_{word:04x}';slotname=name+'_slot'
    culling=(pc,word) in CULLING_SITES
    player=(pc,word) in PLAYER_SITES
    meter=(pc,word) in METER_SITES
    loading=(pc,word) in LOADING_SITES
    if culling and op!='SH2_OP_CMPGE':raise ValueError('Native culling policy is not a signed comparison')
    if player and op!=PLAYER_SITES[pc,word]:raise ValueError('Native player boundary instruction changed')
    if meter and op!=METER_SITES[pc,word]:raise ValueError('Native meter drawing instruction changed')
    if loading and op!=LOADING_SITES[pc,word]:raise ValueError('Native loading-screen instruction changed')
    hook_name='alpha_saturn_viewport_meter' if meter else 'alpha_saturn_viewport_player' if player else 'alpha_saturn_viewport_compare'
    hook=f' {hook_name}(c,pc,(uint16_t)i.raw);'
    start=[f'int {name}(sh2 *c){{',' const uint32_t pc=c->pc;',f' const sh2_insn i={init(i)};',
           ' saturn *s=c->sys;(void)s;(void)i;']
    if loading:start+=[' extern void alpha_saturn_loading_screen(sh2 *,uint32_t,uint16_t);',' alpha_saturn_loading_screen(c,pc,(uint16_t)i.raw);']
    if culling or player or meter:start+=[f' extern void {hook_name}(sh2 *,uint32_t,uint16_t);']
    if not i['flags']&1:
        start+=[' c->pc=pc+2;',' if(!alpha_semantics(c,&i))return 0;']
        if culling or player or meter:start+=[hook]
        start+=[' ++c->cycles;return 1;','}']
    elif op=='SH2_OP_TRAPA':
        start+=[' R[15]-=4;bus_w32(s,R[15],c->sr);',' R[15]-=4;bus_w32(s,R[15],pc+2);',
                f' c->pc=bus_r32(s,c->vbr+{i["imm"]*4}u);c->cycles+=8;return 1;','}']
    else:
        if op in ('SH2_OP_BRA','SH2_OP_BSR','SH2_OP_BT','SH2_OP_BF','SH2_OP_BTS','SH2_OP_BFS'):
            target='i.target'
        elif op in ('SH2_OP_JMP','SH2_OP_JSR'):target=f'R[{i["n"]}]'
        elif op in ('SH2_OP_BRAF','SH2_OP_BSRF'):target=f'pc+4+R[{i["n"]}]'
        elif op=='SH2_OP_RTS':target='c->pr'
        elif op=='SH2_OP_RTE':target=None
        else:raise ValueError('Unsupported observed branch: '+op)
        if target is None:
            start+=[' uint32_t target=bus_r32(s,R[15]);R[15]+=4;',
                    ' uint32_t new_sr=bus_r32(s,R[15]);R[15]+=4;']
        else:start+=[f' uint32_t target={target};']
        if i['flags']&2:start+=[' int taken='+('!!T_BIT;' if op in ('SH2_OP_BT','SH2_OP_BTS') else '!T_BIT;')]
        else:start+=[' const int taken=1;']
        if not i['flags']&4:
            start+=[' c->pc=taken?target:pc+2;c->cycles+=taken?3:1;return 1;','}']
        else:
            if i['flags']&8:start+=[' c->pr=pc+4;']
            start+=[' c->pc=pc+4;',' if(!alpha_native_slot(c,pc+2))return 0;']
            if op=='SH2_OP_RTE':start+=[' c->sr=new_sr&SR_MASK;',
                                      ' if(s->irq_depth>0)--s->irq_depth;',
                                      ' if(!s->irq_depth){s->irqall_valid=0;s->irqsave_valid=0;}']
            start+=[' c->pc=taken?target:pc+4;c->cycles+=2;return 2;','}']
    allowed=not i['flags']&1 and (not i['flags']&8192 or op in ('SH2_OP_MOVA','SH2_OP_MOVW_PC','SH2_OP_MOVL_PC'))
    if allowed:
        start += [f'int {slotname}(sh2 *c,uint32_t pc){{',f' const sh2_insn i={init(i)};']
        if loading:start+=[' extern void alpha_saturn_loading_screen(sh2 *,uint32_t,uint16_t);',' alpha_saturn_loading_screen(c,pc,(uint16_t)i.raw);']
        if culling or player or meter:start+=[f' extern void {hook_name}(sh2 *,uint32_t,uint16_t);',' int result=alpha_semantics(c,&i);',' if(result){'+hook+'}',' return result;','}']
        else:start+=[' return alpha_semantics(c,&i);','}']
    return name,slotname if allowed else None,'\n'.join(start)+'\n'


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--ir',type=Path)
    p.add_argument('--output',type=Path,default=Path('/tmp/alpha-saturn-native/generated'))
    p.add_argument('--entry-order',type=Path,help='Persistent append-only entry order, defaults beside the input IR')
    p.add_argument('--pool-equivalent',action='store_true',help='Share new equivalent bodies while retaining the exact PC/word registry and old chunk membership')
    a=p.parse_args()
    if a.ir is None:
        folder=ROOT/'cache/saturn/zero3';compiled=folder/'compiled_ir.jsonl'
        a.ir=compiled if compiled.exists() else folder/'observed_ir.jsonl'
        if compiled.exists():
            closure=json.loads((ROOT/'evidence/saturn_static_flow_closure.json').read_text())
            if (closure.get('observed_ir_sha256')!=file_sha(folder/'observed_ir.jsonl') or
                closure['compiled_ir_sha256']!=file_sha(compiled)):
                raise ValueError('Rebuild original static control flow after changing actual fetch records')
            if a.entry_order is None:a.entry_order=folder/'observed_ir_entry_order.txt'
    rows={};names=op_names()
    with a.ir.open() as source:
        for line in source:
            original=json.loads(line)
            if not original['valid']:raise ValueError('Invalid original instruction')
            i={k:original[k] for k in ('pc','raw','op','flags','n','m','size','imm','disp','target')}
            i['static']=str(original.get('provenance_class','')).startswith('Static ')
            physical=i['pc']&0x07ffffff
            delta=(i['target']-i['pc'])&0xffffffff
            i['pc']=physical;i['target']=(physical+delta)&0xffffffff
            key=(physical,i['raw'])
            if key in rows:
                for k in ('op','flags','n','m','size','imm','disp','target'):
                    if rows[key][k]!=i[k]:raise ValueError('Inconsistent alias semantics')
            else:rows[key]=i
    if not rows:raise ValueError('No observed original instruction records')
    a.output.mkdir(parents=True,exist_ok=True)
    # Preserve existing translation-unit membership when more original code is
    # traced. Inserting one new address into a globally sorted table otherwise
    # changes every later source chunk and needlessly recompiles known code.
    registry_path=a.output/'registry.c'
    order_path=a.entry_order or a.ir.with_name(a.ir.stem+'_entry_order.txt')
    previous=[]
    if order_path.exists():
        for line in order_path.read_text().splitlines():
            pc,word=line.split()
            previous.append((int(pc,16),int(word,16)))
    elif registry_path.exists():
        previous=[(int(pc),int(word)) for pc,word in re.findall(r'^ \{(\d+)u,(\d+)u,',registry_path.read_text(),re.M)]
    if len(previous)!=len(set(previous)):raise ValueError('Duplicate prior native entry')
    if any(key not in rows for key in previous):
        raise ValueError('Trace no longer contains all previously compiled versions; use a matching entry order and fresh output directory')
    previous_set=set(previous)
    ordered=previous+sorted(key for key in rows if key not in previous_set)
    pool_path=order_path.with_suffix('.bodies.json')
    pooled=a.pool_equivalent or pool_path.exists()
    owners=list(range(len(ordered)));bodies=[];covered=set();pool_count=0
    if pool_path.exists():
        pool=json.loads(pool_path.read_text());pool_count=pool['entry_count']
        prefix=''.join(f'{pc:08x} {word:04x}\n' for pc,word in previous[:pool_count])
        if (pool.get('schema')!=1 or pool_count>len(previous) or
                pool['entry_order_sha256']!=hashlib.sha256(prefix.encode()).hexdigest()):
            raise ValueError('Body sharing metadata does not match the persistent entry order')
        bodies=pool['bodies'];body_set=set(bodies)
        if len(body_set)!=len(bodies) or any(n<0 or n>=pool_count for n in bodies):
            raise ValueError('Invalid persistent native body order')
        covered=set(bodies)
        for index,owner in pool['aliases']:
            if index in covered or not 0<=index<pool_count or owner not in body_set:
                raise ValueError('Invalid persistent body alias')
            if body_signature(rows[ordered[index]],names)!=body_signature(rows[ordered[owner]],names):
                raise ValueError('Persistent body alias no longer has identical semantics')
            owners[index]=owner;covered.add(index)
        if covered!=set(range(pool_count)):raise ValueError('Incomplete persistent body map')
    # Previously emitted bodies never move. This also handles a prior unpooled
    # build, so adding coverage does not invalidate every existing object file.
    bodies.extend(range(pool_count,len(previous)))
    equivalents={}
    for index in bodies:equivalents.setdefault(body_signature(rows[ordered[index]],names),index)
    for index in range(len(previous),len(ordered)):
        sig=body_signature(rows[ordered[index]],names)
        owner=equivalents.get(sig) if pooled else None
        if owner is None:
            bodies.append(index);equivalents.setdefault(sig,index)
        else:owners[index]=owner
    order_path.parent.mkdir(parents=True,exist_ok=True)
    order_text=''.join(f'{pc:08x} {word:04x}\n' for pc,word in ordered)
    (a.output/'semantics.h').write_text(semantics_header())
    declarations=[];chunk=[];chunk_count=0;body_names={}
    def write_chunk(parts):
        nonlocal chunk_count
        (a.output/f'aot_{chunk_count:04d}.c').write_text('#include "semantics.h"\n#include "sh2_native_registry.h"\n'+''.join(parts))
        chunk_count+=1
    for index in bodies:
        i=rows[ordered[index]]
        name,slot,code=function(i,names);chunk.append(code)
        body_names[index]=(name,slot)
        declarations.append(f'extern int {name}(sh2 *);\n')
        if slot:declarations.append(f'extern int {slot}(sh2 *,uint32_t);\n')
        if len(chunk)==256:write_chunk(chunk);chunk=[]
    if chunk:write_chunk(chunk)
    with registry_path.open('w') as registry:
        registry.write('#include "sh2_native_registry.h"\n'+''.join(declarations)+'const alpha_sh2_native_entry alpha_sh2_entries[]={\n')
        for index,key in enumerate(ordered):
            i=rows[key];name,slot=body_names[owners[index]]
            registry.write(f' {{{i["pc"]}u,{i["raw"]}u,{i["flags"]}u,{name},{slot or "NULL"}}},\n')
        registry.write('};\n'+f'const unsigned alpha_sh2_entry_count={len(ordered)};\n')
    order_path.write_text(order_text)
    if pooled:
        pool=dict(schema=1,entry_count=len(ordered),entry_order_sha256=hashlib.sha256(order_text.encode()).hexdigest(),
                  bodies=bodies,aliases=[[index,owner] for index,owner in enumerate(owners) if index!=owner])
        pool_path.write_text(json.dumps(pool,separators=(',',':'))+'\n')
    static_versions=sum(i['static'] for i in rows.values())
    report=dict(ir_sha256=file_sha(a.ir),pc_opcode_versions=len(ordered),
                actual_fetch_versions=len(ordered)-static_versions,static_control_flow_versions=static_versions,
                native_bodies=len(bodies),shared_body_entries=len(ordered)-len(bodies),equivalent_body_pooling=pooled,
                chunks=chunk_count,runtime_cpu_decode=False,runtime_code_generation=False,
                previous_entry_count=len(previous),added_entry_count=len(ordered)-len(previous),
                entry_order_sha256=hashlib.sha256(order_path.read_bytes()).hexdigest(),
                translation_unit_order='Preserved prior entries; appended newly observed PC/word versions',
                all_guest_code_coverage_claimed=False,overlay_versions='Exact precompiled PC/word pairs from actual fetches or deterministic original-image control flow',
                missing_entry_policy='Stop; no interpreter fallback')
    (a.output/'manifest.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))


if __name__=='__main__':main()
