#!/usr/bin/env python3
"""Specialize observed, original Matching Service ARM code before player build."""
import hashlib,json,re
from pathlib import Path
from emit_naomi_arm import emit_specializations
from build_naomi_check import ROOT,RUNTIME
def generate():
 traces=ROOT/'build/dreamcast_trace';rows={};identities=set();images=[]
 retained=ROOT/'cache/dreamcast/zero3ms';program=retained/'sound-driver.bin';observed=retained/'arm-trace.json'
 if program.exists():
  data=program.read_bytes()
  if hashlib.sha256(data).hexdigest()!='3a1e668e175ebcc4e3c21af1030ab0605be8c538018f6db9c508e6ecd9de94c5':raise ValueError('Retained original Dreamcast sound program differs')
  identities.add(data[:64]);images.append(program)
  if observed.exists():rows.update({int(pc,16):int(op,16)for pc,op in json.loads(observed.read_text())['instructions'].items()})
 for log in sorted(traces.glob('run*.log')):
  image=traces/log.stem/'arm-reset.bin'
  if not image.exists():continue
  data=image.read_bytes();identities.add(data[:64]);images.append(image)
  if hashlib.sha256(data).hexdigest()!='3a1e668e175ebcc4e3c21af1030ab0605be8c538018f6db9c508e6ecd9de94c5':raise ValueError('Original Dreamcast sound program differs')
  if not program.exists():program.write_bytes(data)
  for m in re.finditer(r'DC_TRACE_ARM pc=([0-9a-f]+) opcode=([0-9a-f]+)',log.read_text()):
   pc,op=int(m[1],16),int(m[2],16)
   if pc&3 or int.from_bytes(data[pc:pc+4],'little')!=op:raise ValueError(f'Original ARM image differs at {pc:08x}')
   if pc in rows and rows[pc]!=op:raise ValueError('Conflicting original ARM observations')
   rows[pc]=op
 if len(identities)!=1:raise ValueError('Expected one original Dreamcast sound program')
 data=program.read_bytes()
 for pc,op in rows.items():
  if pc&3 or pc+4>len(data)or int.from_bytes(data[pc:pc+4],'little')!=op:raise ValueError(f'Retained ARM observation differs at {pc:08x}')
 observed.write_text(json.dumps(dict(original_sha256=hashlib.sha256(data).hexdigest(),instructions={f'{pc:08x}':f'{op:08x}'for pc,op in sorted(rows.items())}),indent=2)+'\n')
 # Trace anchors are real executed code. Compile both sides of their direct
 # branches as well, so different voices and channel allocation do not require
 # a new runtime instruction decoder. Stop at indirect PC writes and returns.
 anchors=dict(rows)
 dispatch=json.loads((ROOT/'reference/dreamcast_sound_dispatch_tables.json').read_text())
 if hashlib.sha256(data).hexdigest()!=dispatch['original_sha256']:raise ValueError('Dreamcast sound dispatch image differs')
 for guard in dispatch['source_guards']:
  low,high=int(guard['start'],16),int(guard['end'],16)
  if hashlib.sha256(data[low:high]).hexdigest()!=guard['sha256']:raise ValueError('Original sound dispatch contract differs')
 table_entries=[]
 for table in dispatch['tables']:
  for pc in range(int(table['base'],16),int(table['base'],16)+4*table['entries'],4):
   op=int.from_bytes(data[pc:pc+4],'little')
   if op&0xff000000!=0xea000000:raise ValueError('Original sound table entry is not an unconditional branch')
   rows[pc]=op;table_entries.append(pc)
 pending=list(rows);visited=set()
 while pending:
  pc=pending.pop()
  if pc in visited:continue
  if pc&3 or pc<0 or pc+4>len(data):raise ValueError('ARM branch leaves original sound image')
  visited.add(pc)
  if len(visited)>16384:raise ValueError('Unexpectedly large ARM control-flow closure')
  op=int.from_bytes(data[pc:pc+4],'little');rows[pc]=op;cond=op>>28;group=(op>>25)&7
  if cond==15:continue
  if group==5:
   displacement=op&0xffffff
   if displacement&0x800000:displacement-=0x1000000
   pending.append(pc+8+4*displacement)
   if cond!=14 or op&(1<<24):pending.append(pc+4)
   continue
  indirect=(op&0x0ffffff0)==0x012fff10
  indirect|=group==4 and bool(op&(1<<20)) and bool(op&(1<<15))
  indirect|=((op>>26)&3)==1 and bool(op&(1<<20)) and ((op>>12)&15)==15
  indirect|=((op>>26)&3)==0 and ((op>>12)&15)==15 and ((op>>21)&15)not in (8,9,10,11)
  if not indirect or cond!=14:pending.append(pc+4)
 (retained/'arm-static-closure.json').write_text(json.dumps(dict(original_sha256=hashlib.sha256(data).hexdigest(),trace_anchors=len(anchors),source_dispatch_entries=len(table_entries),compiled_locations=len(rows),method='Observed anchors plus source-bounded original dispatch tables; direct branches and conditional fallthrough; stop at indirect PC writes',runtime_decoder=False),indent=2)+'\n')
 out=ROOT/'cache/aot/dreamcast_sound_native';out.mkdir(parents=True,exist_ok=True)
 header='''#pragma once
#include <span>
#include "dream/runtime/aica/arm7.h"
namespace alpha::dreamcast {dream::aica::Arm7::NativeExecutor select_sound_driver(std::span<const std::uint8_t>);}
'''
 source='''#include "sound_drivers.h"
#include "arm7_native_ops.h"
#include <algorithm>
#include <array>
#include <stdexcept>
#include <cstdio>
namespace dream::aica {
'''+emit_specializations(RUNTIME,rows.values())+'''
}
namespace alpha::dreamcast {
static void game_driver(dream::aica::Arm7& a){switch(a.next_pc()){
'''+''.join(f'case 0x{pc:08x}u:a.execute_native<0x{op:08x}u>();return;\n'for pc,op in sorted(rows.items()))+'''
default:std::fprintf(stderr,"DREAMCAST_SOUND_MISSING pc=%08x\\n",a.next_pc());throw std::runtime_error("Uncompiled Dreamcast sound target");}}
dream::aica::Arm7::NativeExecutor select_sound_driver(std::span<const std::uint8_t> data){
 constexpr std::array<std::uint8_t,64> identity={'''+','.join(str(v)for v in next(iter(identities)))+'''};
 if(data.size()<64||!std::equal(identity.begin(),identity.end(),data.begin()))throw std::runtime_error("Unknown Dreamcast sound program");return &game_driver;
}}
'''
 for name,text in [('sound_drivers.h',header),('sound_drivers.cpp',source)]:
  path=out/name
  if not path.exists()or path.read_text()!=text:path.write_text(text)
 report=dict(compiled_locations=len(rows),unique_opcodes=len(set(rows.values())),original_images={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest()for p in images},generated_sha256=hashlib.sha256(source.encode()).hexdigest(),runtime_decoder=False,changed_instruction_rejected=True,missing_target_rejected=True)
 (out/'module.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));return out
if __name__=='__main__':generate()
