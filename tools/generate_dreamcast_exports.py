#!/usr/bin/env python3
"""Compile original source-backed callback exports into bounded native units."""
import hashlib,json,subprocess
from build_naomi_check import ROOT
from sh4_native_adapters import adapt
def main():
 cache=ROOT/'cache/aot/dreamcast_zero3ms';image=ROOT/'cache/dreamcast/zero3ms/1ST_READ.BIN';data=image.read_bytes();base=0x8c010000
 record=json.loads((ROOT/'reference/dreamcast_main_exports.json').read_text());assert hashlib.sha256(data).hexdigest()==record['original_sha256']
 known=set()
 for pattern in ['game.json','extensions.json','extra_[0-9][0-9][0-9].json','table_[0-9][0-9][0-9].json','imports_[0-9][0-9][0-9].json']:
  for p in cache.glob(pattern):known|={int(f['entry'],0)for f in json.loads(p.read_text())['functions']}
 seeds=set()
 for row in record['entries']:
  target=int(row['entry'],0);assert not target&1 and base<=target<base+len(data)
  assert row['original_pointer_addresses']
  for addr in row['original_pointer_addresses']:
   at=int(addr,0)-base;assert at>=0 and not at&3 and int.from_bytes(data[at:at+4],'little')==target
  seeds.add(target)
 translator=ROOT/'build/naomi_native_services/dream-translate';result=cache/'exports-discovered.json'
 subprocess.run([str(translator),'discover','--image',str(image),'--base',hex(base),'--no-sweep','--no-pointers',*[x for entry in sorted(seeds-known)for x in ['--entry',hex(entry)]],'--out',str(result)],check=True)
 rows=json.loads(result.read_text());functions=[f for f in rows['functions']if int(f['entry'],0)not in known];generated=[]
 for i in range(0,len(functions),128):
  stem='exports_'+str(i//128).zfill(3);subset=cache/(stem+'.json');subset.write_text(json.dumps(dict(rows,functions=functions[i:i+128]),indent=2)+'\n');source=cache/(stem+'.cpp')
  with (cache/(stem+'.log')).open('w')as log:subprocess.run([str(translator),'emit','--image',str(image),'--base',hex(base),'--functions',str(subset),'--no-fold','--out',str(source)],stdout=log,stderr=log,check=True)
  native=cache/(stem+'_native.cpp');native.write_text(adapt(source.read_text()));source.unlink();generated.append(dict(path=str(native.relative_to(ROOT)),sha256=hashlib.sha256(native.read_bytes()).hexdigest()))
 (cache/'exports-module.json').write_text(json.dumps(dict(original_sha256=record['original_sha256'],source_backed_exports=len(seeds),new_functions=len(functions),bounded_functions_per_unit=128,instruction_sweep=False,runtime_decoder=False,generated=generated),indent=2)+'\n');print('Native export functions',len(functions),'units',len(generated))
if __name__=='__main__':main()
