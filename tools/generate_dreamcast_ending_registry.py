#!/usr/bin/env python3
"""Bind source-verified ending overlays, sharing only byte-identical native units."""
import gzip,hashlib,json
from pathlib import Path
from build_naomi_check import ROOT
from generate_dreamcast_endings import materialize

def sha(b):return hashlib.sha256(b).hexdigest()
def generate():
 out=ROOT/'cache/aot/dreamcast_endings';records=json.loads((out/'modules.json').read_text())
 assert len(records)==33 and len({r['name']for r in records})==33
 canonical={};aliases={}
 for row in records:
  for variant in row['variants']:
   for unit in variant['units']:
    raw=gzip.decompress((ROOT/unit['source_pack']).read_bytes());assert sha(raw)==unit['source_sha256']
    normalized=raw.decode().replace(unit['tag'],'ENDING_UNIT')
    key=sha(normalized.encode());tag='ENDSHARED_'+key[:24]
    if key not in canonical:
     data=normalized.replace('ENDING_UNIT',tag).encode();pack=out/(tag+'_native.cpp.gz');pack.write_bytes(gzip.compress(data,mtime=0))
     canonical[key]=dict(tag=tag,source_pack=str(pack.relative_to(ROOT)),source_sha256=sha(data),functions=unit['functions']);materialize(canonical[key])
    aliases[unit['tag']]=tag
 declarations='\n'.join('const FunctionEntry* table_'+u['tag']+'(std::size_t&);'for u in canonical.values())
 source='''#include "ending_modules.h"
#include "language_resources.h"
#include "character_modules.h"
#include "../naomi/native_memory.h"
#include "dream/runtime/sh4/abi.h"
#include <sodium.h>
#include <stdexcept>
#include <cstring>
#include <cstdio>
#include <vector>
namespace dream::sh4 {void replace_function_range(std::uint32_t,std::uint32_t,const FunctionEntry*,std::size_t);}
namespace dream::gen {using namespace dream::sh4;
'''+declarations+'\n}\nnamespace alpha::dreamcast {\n'
 for row in records:
  name=row['name'];image=(ROOT/'cache/dreamcast/english_endings'/(name+'_english.bin')).read_bytes();english=next(v for v in row['variants']if v['language']=='english');assert sha(image)==english['sha256']
  source+='static constexpr std::uint8_t image_'+name+'[]={'+','.join(map(str,image))+'};\n'
  for v in row['variants']:
   source+='static const dream::sh4::FunctionEntry* combined_'+v['tag']+'(std::size_t& count){static const auto table=[] {std::vector<dream::sh4::FunctionEntry> entries;std::size_t n;const dream::sh4::FunctionEntry* p;'
   for unit in v['units']:source+='p=dream::gen::table_'+aliases[unit['tag']]+'(n);entries.insert(entries.end(),p,p+n);'
   source+='return entries;}();count=table.size();return table.data();}\n'
 source+='''struct Module {std::uint32_t lba,bytes;const char* name;const char* sha;const std::uint8_t* english;std::uint32_t english_bytes;const char* english_sha;const dream::sh4::FunctionEntry*(*japanese_table)(std::size_t&);const dream::sh4::FunctionEntry*(*english_table)(std::size_t&);};
static const Module modules[]={
'''
 for r in records:
  english=next(v for v in r['variants']if v['language']=='english')
  source+='{'+str(r['lba'])+','+str(r['original_bytes'])+',"'+r['name']+'","'+r['original_sha256']+'",image_'+r['name']+','+str(english['bytes'])+',"'+english['sha256']+'",combined_'+r['name']+'_JP,combined_'+r['name']+'_EN},\n'
 source+='''};
static thread_local const Module* pending=nullptr;
void cancel_ending_module(){pending=nullptr;bind_english_ending_text(nullptr,0);}
void reset_ending_modules(){cancel_ending_module();dream::sh4::replace_function_range(0x8c800000,0x8c814000,nullptr,0);}
void install_ending_module(std::uint32_t lba,std::uint32_t sectors,std::uint32_t destination,dream::mem::DcMemory&){
 for(const auto& module:modules)if(module.lba==lba){
  forget_character_module_slot(0);cancel_ending_module();pending=&module;
  std::fprintf(stderr,"DREAMCAST_ENDING_READ name=%s lba=%u sectors=%u staging=%08X\\n",module.name,lba,sectors,destination);return;
 }
}
bool activate_ending_module(std::uint32_t target,dream::mem::DcMemory& memory,GameLanguage language){
 const auto physical=target&0x1fffffffu;if(physical<0x0c800000u||physical>=0x0c814000u||!pending)return false;
 const auto& module=*pending;unsigned char expected[32],actual[32];
 sodium_hex2bin(expected,32,module.sha,64,nullptr,nullptr,nullptr);crypto_hash_sha256(actual,memory.ram()+0x800000,module.bytes);
 if(std::memcmp(expected,actual,32))throw std::runtime_error("Dreamcast copied ending differs from original Matching Service");
 if(language==GameLanguage::English){
  for(std::uint32_t i=0;i<module.english_bytes;++i)alpha::naomi::memory::write8(memory,0x8c800000u+i,module.english[i]);
  sodium_hex2bin(expected,32,module.english_sha,64,nullptr,nullptr,nullptr);crypto_hash_sha256(actual,memory.ram()+0x800000,module.english_bytes);
  if(std::memcmp(expected,actual,32))throw std::runtime_error("Dreamcast English ending adaptation differs");
 }
 bind_english_ending_text(language==GameLanguage::English?module.english:nullptr,language==GameLanguage::English?module.english_bytes:0);
 std::size_t count;const auto* table=language==GameLanguage::English?module.english_table(count):module.japanese_table(count);
 dream::sh4::replace_function_range(0x8c800000,0x8c814000,table,count);pending=nullptr;
 std::fprintf(stderr,"DREAMCAST_ENDING name=%s language=%s functions=%zu verified_sha256=%s\\n",module.name,languageArgument(language),count,language==GameLanguage::English?module.english_sha:module.sha);
 return dream::sh4::find_function(target,&memory)!=nullptr;
}
}
'''
 p=out/'ending_registry.cpp';p.write_text(source)
 report=dict(modules=33,variants=66,unique_native_units=len(canonical),unshared_native_units=sum(len(v['units'])for r in records for v in r['variants']),sharing_requires_exact_normalized_source=True,compiled_units=list(canonical.values()),aliases=aliases,registry_sha256=sha(source.encode()),whole_original_file_verified_before_activation=True,character_banks_b_c_preserved=True,runtime_cpu_decoder=False)
 (out/'registry.json').write_text(json.dumps(report,indent=2)+'\n');print('Ending registry:',report['unique_native_units'],'unique native units for33modules')
 return [materialize(u)for u in canonical.values()]
if __name__=='__main__':generate()
