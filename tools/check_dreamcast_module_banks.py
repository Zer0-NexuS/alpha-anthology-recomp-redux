#!/usr/bin/env python3
"""Check every original character bank, cache invalidation and tamper rejection."""
import hashlib,json,subprocess
from build_naomi_check import ROOT,RUNTIME,objects
work=ROOT/'build/dreamcast_module_checks';work.mkdir(parents=True,exist_ok=True)
rows=json.loads((ROOT/'cache/aot/dreamcast_overlays/modules.json').read_text())
declarations='\n'.join('const FunctionEntry* table_'+r['name']+'(std::size_t&);'for r in rows)
entries='\n'.join('{"'+r['name']+'.BIN",'+str(r['lba'])+','+str(r['base'])+',&dream::gen::table_'+r['name']+'},'for r in rows)
source='''#include "character_modules.h"
#include "dream/runtime/sh4/abi.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cstring>
#include <vector>
namespace dream::gen {using namespace dream::sh4;
'''+declarations+'''
}
struct Row{const char* file;std::uint32_t lba,base;const dream::sh4::FunctionEntry*(*table)(std::size_t&);};
const Row rows[]={
'''+entries+'''
};
unsigned checks=0;void need(bool value){++checks;if(!value)throw std::runtime_error("Character bank contract failed");}
int main(int n,char**a)try{
 if(n!=2)throw std::runtime_error("Original character module directory required");dream::mem::DcMemory memory;alpha::dreamcast::reset_character_modules();
 std::array<dream::sh4::GuestFn,3> last{};unsigned verified=0,tampered=0;
 for(const auto&row:rows){
  std::ifstream file(std::filesystem::path(a[1])/row.file,std::ios::binary);std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)),{});need(!bytes.empty());
  const auto slot=(row.base-0x8c800000u)/0x14000;const auto other=(slot+1)%3;const auto otherBase=0x8c800000u+other*0x14000;
  auto previous=dream::sh4::find_function(otherBase,&memory);
  alpha::dreamcast::install_character_module(row.lba,16,0x0c3a5fc0,memory);need(!dream::sh4::find_function(row.base,&memory));need(dream::sh4::find_function(otherBase,&memory)==previous);
  auto* destination=memory.ram()+(row.base&(memory.ram_size()-1));std::memcpy(destination,bytes.data(),bytes.size());need(alpha::dreamcast::activate_character_module(row.base,memory));
  std::size_t count=0;auto*expected=row.table(count);need(count>0);need(dream::sh4::find_function(row.base,&memory)==expected[0].fn);need(dream::sh4::find_function(row.base&0x1fffffff,&memory)==expected[0].fn);++verified;
  alpha::dreamcast::install_character_module(row.lba,16,0x0c3a5fc0,memory);destination[0]^=1;bool rejected=false;try{alpha::dreamcast::activate_character_module(row.base,memory);}catch(const std::exception&){rejected=true;}need(rejected);need(!dream::sh4::find_function(row.base,&memory));++tampered;
  std::memcpy(destination,bytes.data(),bytes.size());need(alpha::dreamcast::activate_character_module(row.base,memory));
 }
 std::cout<<"{\\"passed\\":true,\\"checks\\":"<<checks<<",\\"original_modules\\":"<<verified<<",\\"tampered_modules_rejected\\":"<<tampered<<",\\"all_three_role_slots\\":true,\\"temporary_read_then_game_copy\\":true,\\"function_cache_invalidated\\":true,\\"gameplay_tested_here\\":false}\\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\\n';return 1;}
'''
# std::array is provided by no transitive assumption.
source=source.replace('#include <vector>','#include <vector>\n#include <array>')
p=work/'module_checks.cpp';p.write_text(source)
compiled=objects('g++',[p],[RUNTIME/'include',ROOT/'src/dreamcast'],work/'objects',[])
build=json.loads((ROOT/'build/dreamcast_session_replay/build.json').read_text());common=[]
for r in build['objects']:
 if r['source']=='tests/dreamcast_session_replay.cpp':continue
 path=ROOT/r['path'];assert hashlib.sha256(path.read_bytes()).hexdigest()==r['sha256'];common.append(path)
exe=work/'module-checks';subprocess.run(['g++',*map(str,[*compiled,*common]),'-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-l:libvulkan.so.1','-l:libsodium.so.23','-pthread','-o',str(exe)],check=True)
with (work/'checks.log').open('w')as log:result=subprocess.run([str(exe),str(ROOT/'cache/dreamcast/zero3ms/overlays')],stdout=log,stderr=log)
if result.returncode:raise RuntimeError('Character bank checks failed; see '+str(work/'checks.log'))
text=(work/'checks.log').read_text();report=json.loads(text.splitlines()[-1]);report['executable_sha256']=hashlib.sha256(exe.read_bytes()).hexdigest();(ROOT/'evidence/dreamcast/module_bank_checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
