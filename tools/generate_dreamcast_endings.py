#!/usr/bin/env python3
"""Generate bounded native ending units; retain exact source compressed."""
import argparse,gzip,hashlib,json,re,struct,subprocess
from pathlib import Path
from build_naomi_check import ROOT
from sh4_native_adapters import adapt
BASE=0x8c800000;LIMIT=BASE+0x14000
TMP=Path('/tmp/alpha-dreamcast-ending-aot')
def sha(b):return hashlib.sha256(b).hexdigest()
def materialize(unit):
 target=TMP/(unit['tag']+'_native.cpp');target.parent.mkdir(parents=True,exist_ok=True)
 if not target.exists()or sha(target.read_bytes())!=unit['source_sha256']:
  data=gzip.decompress((ROOT/unit['source_pack']).read_bytes());assert sha(data)==unit['source_sha256'];target.write_bytes(data)
 return target

def generate(names=None):
 originals=ROOT/'cache/dreamcast/zero3ms/endings';donor=ROOT/'cache/dreamcast/english_donor';out=ROOT/'cache/aot/dreamcast_endings';out.mkdir(parents=True,exist_ok=True);TMP.mkdir(exist_ok=True);images=ROOT/'cache/dreamcast/english_endings';images.mkdir(exist_ok=True)
 source=json.loads((originals/'originals.json').read_text())['modules'];mapping=json.loads((ROOT/'reference/dreamcast_ending_import_map.json').read_text());assert mapping['all_outside_imports_resolved']and not mapping['ambiguous'];remap={int(a,0):int(b,0)for a,b in mapping['resolved_map'].items()};translator=ROOT/'build/naomi_native_services/dream-translate';records={r['name']:r for r in json.loads((out/'modules.json').read_text())}if(out/'modules.json').exists()else{}
 for row in source:
  name=row['name']
  if names and name not in names:continue
  jp=(originals/(name+'.BIN')).read_bytes();usa=(donor/(name+'.BIN')).read_bytes();assert sha(jp)==row['original_sha256']and sha(usa)==row['usa_sha256'];assert max(len(jp),len(usa))<0x14000
  assert struct.unpack_from('<H',usa,0xde)[0]==0x000b
  assert struct.unpack_from('<H',jp,0xe2)[0]==0xe02d and struct.unpack_from('<H',jp,0xfa)[0]==0x0425
  english=bytearray(usa);changes=[]
  for offset in range(0,len(usa)-3,4):
   value=struct.unpack_from('<I',usa,offset)[0]
   if 0x8c010000<=value<BASE:
    assert value in remap,(name,hex(offset),hex(value));target=remap[value];struct.pack_into('<I',english,offset,target);changes.append(dict(offset=offset,original=hex(value),matching=hex(target)))
  image=images/(name+'_english.bin');image.write_bytes(english);variants=[]
  for language,blob,path in [('japanese',jp,originals/(name+'.BIN')),('english',bytes(english),image)]:
   tag=name+'_'+('JP'if language=='japanese'else'EN');state=out/(tag+'-state.json');signature=sha(blob+translator.read_bytes()+b'ending-native-v2-bounded128-matching-reward');units=[]
   if state.exists()and json.loads(state.read_text()).get('signature')==signature:
    units=json.loads(state.read_text())['units']
    for unit in units:materialize(unit)
   else:
    functions=out/(tag+'.json')
    with (out/(tag+'.log')).open('w')as log:
     subprocess.run([str(translator),'discover','--image',str(path),'--base',hex(BASE),'--no-sweep','--entry',hex(BASE),'--entry',hex(BASE+0x4e),'--out',str(functions)],stdout=log,stderr=log,check=True)
    rows=json.loads(functions.read_text());all_functions=rows['functions'];reward_found=False
    for first in range(0,len(all_functions),128):
     part=tag+'_'+str(first//128).zfill(3);subset=TMP/(part+'.json');raw=TMP/(part+'.cpp');subset.write_text(json.dumps(dict(rows,functions=all_functions[first:first+128])))
     with (out/(part+'.log')).open('w')as log:subprocess.run([str(translator),'emit','--image',str(path),'--base',hex(BASE),'--functions',str(subset),'--no-fold','--out',str(raw)],stdout=log,stderr=log,check=True)
     text=raw.read_text();registrar='struct Registrar {\n    Registrar() { register_functions(kTable, sizeof kTable / sizeof kTable[0]); }\n} registrar;';assert text.count(registrar)==1;text=text.replace(registrar,'');closing='}  // namespace\n}  // namespace dream::gen';assert text.count(closing)==1;text=text.replace(closing,'}  // namespace\nconst FunctionEntry* table_'+part+'(std::size_t& count){count=sizeof kTable/sizeof kTable[0];return kTable;}\n}  // namespace dream::gen')
     text=re.sub(r'fn_([0-9a-f]{8})\(c, m\);',lambda m:f'call_indirect(c, m, 0x{m[1]}u);',text);text=re.sub(r'\bfn_([0-9a-f]{8})(?=__|\b)',lambda m:m[0]+'_'+part,text)
     if language=='english'and'// 0x8c8000de: rts'in text:
      text=text.replace('// 0x8c8000de: rts','alpha::dreamcast::matching_ending_rewards(m);\n    // 0x8c8000de: rts');text='#include "ending_modules.h"\n'+text;reward_found=True
     native=adapt(text).encode();pack=out/(part+'_native.cpp.gz');pack.write_bytes(gzip.compress(native,mtime=0));unit=dict(tag=part,source_pack=str(pack.relative_to(ROOT)),source_sha256=sha(native),functions=len(all_functions[first:first+128]));units.append(unit);materialize(unit);raw.unlink();subset.unlink();print(part,'generated',len(native),flush=True)
    assert language!='english'or reward_found
    state.write_text(json.dumps(dict(signature=signature,source_sha256=sha(blob),instruction_sweep=False,runtime_decoder=False,original_matching_extra_unlock_preserved=True,units=units),indent=2)+'\n')
   variants.append(dict(language=language,tag=tag,bytes=len(blob),sha256=sha(blob),units=units,function_count=sum(u['functions']for u in units)))
  records[name]=dict(name=name,lba=row['lba'],base=BASE,original_bytes=len(jp),original_sha256=sha(jp),usa_source_sha256=sha(usa),import_bindings=changes,variants=variants)
  (out/'modules.json').write_text(json.dumps(list(records.values()),indent=2)+'\n');print(name,[(v['language'],v['function_count'])for v in variants],flush=True)
 return list(records.values())
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('names',nargs='*');a=p.parse_args();generate(set(a.names)or None)
