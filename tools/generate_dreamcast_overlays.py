#!/usr/bin/env python3
"""Compile original character modules with live-code identity guards."""
import argparse,hashlib,json,re,struct,subprocess
from pathlib import Path
from build_naomi_check import ROOT
from sh4_native_adapters import adapt
def generate(names,complete=False):
 originals=ROOT/'cache/dreamcast/zero3ms/overlays';out=ROOT/'cache/aot/dreamcast_overlays';out.mkdir(parents=True,exist_ok=True)
 translator=ROOT/'build/naomi_native_services/dream-translate';logs=[*(ROOT/'build/dreamcast_trace').glob('run*.log'),*(ROOT/'build/dreamcast_native').glob('*.log')];observed=[]
 for p in logs:
  for m in re.finditer(r'DC_TRACE_TARGET from=([0-9a-f]+) target=([0-9a-f]+) bytes=([0-9a-f]+)',p.read_text()):observed.append((int(m[2],16),bytes.fromhex(m[3])))
 records=[]
 for name in names:
  image=originals/(name+'.BIN');data=image.read_bytes();base=0x8c800000+'ABC'.index(name[-1])*0x14000;entries={base}
  for target,prefix in observed:
   offset=target-base
   if 0<=offset<len(data)-128 and data[offset:offset+64]==prefix[:64]:entries.add(target)
  state=out/(name+'-state.json');signature=hashlib.sha256(data+repr((sorted(entries),complete,'load-verified-bank-v1')).encode()).hexdigest();destination=out/(name+'_native.cpp')
  if not state.exists()or json.loads(state.read_text())['signature']!=signature:
   functions=out/(name+'.json');raw=out/(name+'.cpp');log=out/(name+'.log')
   with log.open('w')as stream:
    subprocess.run([str(translator),'discover','--image',str(image),'--base',hex(base),'--no-sweep',*([]if complete else['--no-pointers']),*[v for entry in sorted(entries)for v in ['--entry',hex(entry)]],'--out',str(functions)],stdout=stream,stderr=stream,check=True)
    subprocess.run([str(translator),'emit','--image',str(image),'--base',hex(base),'--functions',str(functions),'--no-fold','--out',str(raw)],stdout=stream,stderr=stream,check=True)
   source=raw.read_text();rows=json.loads(functions.read_text())['functions']
   registrar='struct Registrar {\n    Registrar() { register_functions(kTable, sizeof kTable / sizeof kTable[0]); }\n} registrar;'
   if source.count(registrar)!=1:raise ValueError('Character module registrar format changed')
   source=source.replace(registrar,'')
   closing='}  // namespace\n}  // namespace dream::gen'
   source=source.replace(closing,'}  // namespace\nconst FunctionEntry* table_'+name+'(std::size_t& count){count=sizeof kTable/sizeof kTable[0];return kTable;}\n}  // namespace dream::gen')
   # Every overlay-to-overlay call resolves against current live code. A shared
   # helper's identity must not permanently bind another character's callee.
   source=re.sub(r'fn_([0-9a-f]{8})\(c, m\);',lambda m:f'call_indirect(c, m, 0x{m[1]}u);',source)
   source=re.sub(r'\bfn_([0-9a-f]{8})(?=__|\b)',lambda m:m[0]+'_'+name,source)
   destination.write_text(adapt(source));state.write_text(json.dumps(dict(signature=signature,source_sha256=hashlib.sha256(data).hexdigest(),base=f'{base:08x}',entries=[f'{v:08x}'for v in sorted(entries)],whole_module_hash_checked_before_activation=True,indirect_overlay_calls=True),indent=2)+'\n')
  records.append(dict(name=name,base=base,bytes=len(data),lba=next(r['lba']for r in json.loads((originals/'originals.json').read_text())if r['file']==image.name),original_sha256=hashlib.sha256(data).hexdigest(),generated=str(destination.relative_to(ROOT)),sha256=hashlib.sha256(destination.read_bytes()).hexdigest()))
 declarations='\n'.join('const FunctionEntry* table_'+r['name']+'(std::size_t&);'for r in records)
 registry='''#include "character_modules.h"
#include "ending_modules.h"
#include "dream/runtime/sh4/abi.h"
#include <sodium.h>
#include <stdexcept>
#include <cstring>
#include <cstdio>
namespace dream::sh4 {void replace_function_range(std::uint32_t,std::uint32_t,const FunctionEntry*,std::size_t);}
namespace dream::gen {using namespace dream::sh4;
'''+declarations+'''
}
namespace alpha::dreamcast {
struct Module {std::uint32_t lba,base,bytes;const char* name;const char* sha;const dream::sh4::FunctionEntry*(*table)(std::size_t&);};
static const Module modules[]={
'''+''.join('{'+str(r['lba'])+','+hex(r['base'])+','+str(r['bytes'])+',"'+r['name']+'","'+r['original_sha256']+'",&dream::gen::table_'+r['name']+'},\n'for r in records)+'''
};
static const Module* pending[3]{};
void forget_character_module_slot(unsigned slot){if(slot>=3)return;pending[slot]=nullptr;const auto base=0x8c800000u+slot*0x14000u;dream::sh4::replace_function_range(base,base+0x14000,nullptr,0);}
void reset_character_modules(){for(unsigned i=0;i<3;++i){pending[i]=nullptr;const auto base=0x8c800000u+i*0x14000u;dream::sh4::replace_function_range(base,base+0x14000,nullptr,0);}}
void install_character_module(std::uint32_t lba,std::uint32_t sectors,std::uint32_t destination,dream::mem::DcMemory&){
 for(const auto& module:modules)if(module.lba==lba){
  const auto slot=(module.base-0x8c800000u)/0x14000u;if(slot==0)cancel_ending_module();pending[slot]=&module;
  dream::sh4::replace_function_range(module.base,module.base+0x14000,nullptr,0);
  std::fprintf(stderr,"DREAMCAST_MODULE_READ name=%s lba=%u sectors=%u staging=%08X target=%08X\\n",module.name,lba,sectors,destination,module.base);return;
 }
}
bool activate_character_module(std::uint32_t target,dream::mem::DcMemory& memory){
 const auto physical=target&0x1fffffffu;if(physical<0x0c800000u||physical>=0x0c83c000u)return false;
 const auto slot=(physical-0x0c800000u)/0x14000u;const auto* selected=pending[slot];if(!selected)return false;const auto& module=*selected;
 unsigned char expected[32],actual[32];sodium_hex2bin(expected,32,module.sha,64,nullptr,nullptr,nullptr);crypto_hash_sha256(actual,memory.ram()+(module.base&(memory.ram_size()-1)),module.bytes);
 if(std::memcmp(expected,actual,32))throw std::runtime_error("Dreamcast copied character module content differs");
 std::size_t count=0;const auto* table=module.table(count);dream::sh4::replace_function_range(module.base,module.base+0x14000,table,count);pending[slot]=nullptr;
 std::fprintf(stderr,"DREAMCAST_MODULE name=%s base=%08X functions=%zu verified_sha256=%s\\n",module.name,module.base,count,module.sha);return dream::sh4::find_function(target,&memory)!=nullptr;
}
}
'''
 (out/'character_registry.cpp').write_text(registry)
 (out/'modules.json').write_text(json.dumps(records,indent=2)+'\n');print('Original Dreamcast character modules compiled:',len(records));return [ROOT/r['generated']for r in records]
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('names',nargs='*');p.add_argument('--complete-roster',action='store_true');a=p.parse_args();names=sorted(p.stem for p in (ROOT/'cache/dreamcast/zero3ms/overlays').glob('*.BIN'))if a.complete_roster else a.names;generate(names,a.complete_roster)
