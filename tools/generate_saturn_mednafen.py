#!/usr/bin/env python3
"""Make a scheduler adapter copy of the owner's pinned Mednafen SH7095 core.

Instruction bodies, decoding, cache, exception and on-chip peripheral code are
retained. Only the original frontend/state debugger and nested slave scheduler
are excluded: the anthology already schedules both CPUs and owns its devices.
"""
import hashlib,json
from pathlib import Path
from generate_saturn_gpu_platform import function,replace_function,once
ROOT=Path(__file__).resolve().parents[1]
PIN=ROOT/'third_party/mednafen-1.32.1/src/ss'
OUT=ROOT/'build/saturn_mednafen'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def adapt_bus(s):
 s='#ifdef ALPHA_SATURN_MEDNAFEN\n#include "mednafen_cpu.h"\n#endif\n'+s
 for size in [8,16,32]:
  name=f'bus_r{size}';a,b,e=function(s,name)
  s=s[:b+1]+f'\n#ifdef ALPHA_SATURN_MEDNAFEN\n uint32_t host_value;if(alpha_mednafen_host_read(s,a,{size//8},&host_value))return (uint{size}_t)host_value;\n#endif\n'+s[b+1:]
  name=f'bus_w{size}';a,b,e=function(s,name)
  s=s[:b+1]+f'\n#ifdef ALPHA_SATURN_MEDNAFEN\n if(alpha_mednafen_host_write(s,a,{size//8},v))return;\n#endif\n'+s[b+1:]
 for name in ['frt_advance','frt_capture']:
  a,b,e=function(s,name)
  guard='(void)c;(void)cycles;return;' if name=='frt_advance' else 'alpha_mednafen_capture(c);return;'
  s=s[:b+1]+'\n#ifdef ALPHA_SATURN_MEDNAFEN\n '+guard+'\n#endif\n'+s[b+1:]
 return s
def main():
 OUT.mkdir(parents=True,exist_ok=True)
 s=(PIN/'sh7095.inc').read_text()
 # State files and the disassembler belong to Mednafen's frontend. No
 # execution implementation occurs after this boundary.
 marker='void SH7095::StateAction(StateMem* sm,'
 if s.count(marker)!=1:raise ValueError('Mednafen frontend boundary changed')
 s=s[:s.index(marker)]
 # The original slave coroutine uses computed-goto labels in an independent
 # scheduler. Both cores instead execute Step through our existing scheduler.
 begin=s.index('#if defined(__GNUC__) && !defined(__clang__)\n #pragma GCC push_options')
 s=s[:begin]
 a=s.index(' if(this == &CPU[1])\n {');b=s.index(' //\n //\n Init(false, false);',a)
 s=s[:a]+s[b:]
 # SetDebugMode only needs to choose dispatch functions when no coroutine
 # can be suspended. Keep precise ID/IF PCs for host service boundaries.
 a=s.index('void SH7095::SetDebugMode(bool DebugMode)');b=s.index('void SH7095::Init(',a)
 s=s[:a]+'''void SH7095::SetDebugMode(bool enabled){
 DM_Setting=enabled;RecalcMRWFP_0();RecalcMRWFP_1_7();
}
\n'''+s[b:]
 for call in ['CPU[1].RunSlaveUntil(timestamp);','CPU[1].RunSlaveUntil_Debug(timestamp);']:
  if call not in s:raise ValueError('Mednafen nested scheduler anchor changed')
  s=s.replace(call,'alpha_mednafen_nested_schedule();')
 # The two trailing macro helper definitions are private to this inclusion.
 s+='\n#undef CHECK_EXIT_RESUME\n'
 (OUT/'sh7095_port.inc').write_text(s)
 h=(PIN/'sh7095.h').read_text()
 h=once(h,' uint32 PC_IF, PC_ID;',' public: // Adapter observes precise pipeline PCs for host ABI boundaries.\n uint32 PC_IF, PC_ID;\n private:')
 (OUT/'sh7095_port.h').write_text(h)
 hooks=['static bool alpha_mednafen_policy_after(sh2 *c,uint32_t pc,uint16_t word){',' switch(pc&0x07ffffffu){']
 for filename,method in [('saturn_viewport_culling.json','compare'),('saturn_player_bounds.json','player'),('saturn_meter_layout.json','meter'),('saturn_camera_bounds.json','camera')]:
  for site in json.loads((ROOT/'reference'/filename).read_text())['sites']:
   hooks.append(f' case {site["pc"]}u: if(word=={site["word"]}u){{shadow(c->is_slave);alpha_saturn_viewport_{method}(c,pc,word);return true;}}break;')
 hooks+=[' default:break;',' }return false;','}']
 (OUT/'policy_hooks.inc').write_text('\n'.join(hooks)+'\n')
 (OUT/'bus_mednafen.c').write_text(adapt_bus(Path('/tmp/alpha-saturn-reference/bus.c').read_text()))
 report=dict(version='1.32.1',source_archive_sha256='de7eb94ab66212ae7758376524368a8ab208234b33796625ca630547dbc83832',
  pinned={p.name:sha(p) for p in sorted(PIN.glob('sh7095*'))},generated_sha256=sha(OUT/'sh7095_port.inc'),
  opcode_bodies_modified=False,cache_and_onchip_peripherals_retained=True,
  excluded='Frontend save-state/debugger/disassembler and nested slave coroutine; existing host scheduler runs both Step instances',
  cpu_backend='Mednafen SH7095 interpreter; not static recompilation')
 (ROOT/'evidence/saturn_mednafen_source.json').write_text(json.dumps(report,indent=2)+'\n')
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()
