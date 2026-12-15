#!/usr/bin/env python3
"""Compile source-bound main-code imports used by original character modules."""
import hashlib,json,subprocess
from build_naomi_check import ROOT
from sh4_native_adapters import adapt
def main():
 cache=ROOT/'cache/aot/dreamcast_zero3ms';image=ROOT/'cache/dreamcast/zero3ms/1ST_READ.BIN';translator=ROOT/'build/naomi_native_services/dream-translate'
 imports=json.loads((ROOT/'reference/dreamcast_character_main_exports.json').read_text());assert hashlib.sha256(image.read_bytes()).hexdigest()==imports['original_main_sha256']
 known=set()
 for p in [cache/'game.json',cache/'extensions.json',*cache.glob('extra_[0-9][0-9][0-9].json'),*cache.glob('table_[0-9][0-9][0-9].json')]:known|={int(r['entry'],0)for r in json.loads(p.read_text())['functions']}
 targets={int(r['address'],0)for r in imports['targets']}-known
 result=cache/'imports-discovered.json';subprocess.run([str(translator),'discover','--image',str(image),'--base','0x8c010000','--no-pointers','--no-sweep',*[v for target in sorted(targets)for v in ['--entry',hex(target)]],'--out',str(result)],check=True)
 rows=json.loads(result.read_text());functions=[r for r in rows['functions']if int(r['entry'],0)not in known];records=[]
 for start in range(0,len(functions),128):
  stem='imports_'+str(start//128).zfill(3);subset=cache/(stem+'.json');subset.write_text(json.dumps(dict(rows,functions=functions[start:start+128]),indent=2)+'\n');source=cache/(stem+'.cpp')
  with (cache/(stem+'.log')).open('w')as log:subprocess.run([str(translator),'emit','--image',str(image),'--base','0x8c010000','--functions',str(subset),'--no-fold','--out',str(source)],stdout=log,stderr=log,check=True)
  native=cache/(stem+'_native.cpp');native.write_text(adapt(source.read_text()));records.append(dict(path=str(native.relative_to(ROOT)),sha256=hashlib.sha256(native.read_bytes()).hexdigest()))
 (cache/'imports-module.json').write_text(json.dumps(dict(source_bound_character_imports=True,instruction_sweep=False,runtime_decoder=False,new_functions=len(functions),generated=records),indent=2)+'\n');print('Original main import functions:',len(functions))
if __name__=='__main__':main()
