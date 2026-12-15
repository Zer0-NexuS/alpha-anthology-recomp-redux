#!/usr/bin/env python3
"""Compile bounded original pointer tables anchored by actual traced callbacks."""
import hashlib,json,subprocess
from build_naomi_check import ROOT
from sh4_native_adapters import adapt

def main():
 cache=ROOT/'cache/aot/dreamcast_zero3ms';image=ROOT/'cache/dreamcast/zero3ms/1ST_READ.BIN';translator=ROOT/'build/naomi_native_services/dream-translate'
 evidence=json.loads((ROOT/'reference/dreamcast_observed_dispatch_tables.json').read_text());assert hashlib.sha256(image.read_bytes()).hexdigest()==evidence['original_sha256']
 known=set()
 for p in [cache/'game.json',cache/'extensions.json',*cache.glob('extra_[0-9][0-9][0-9].json')]:known|={int(r['entry'],0)for r in json.loads(p.read_text())['functions']}
 entries={int(v,0)for v in evidence['new_targets']}-known;result=cache/'main-tables-discovered.json'
 subprocess.run([str(translator),'discover','--image',str(image),'--base','0x8c010000','--no-pointers','--no-sweep',*[value for entry in sorted(entries)for value in ['--entry',hex(entry)]],'--out',str(result)],check=True)
 rows=json.loads(result.read_text());rows['functions']=[r for r in rows['functions']if int(r['entry'],0)not in known];functions=rows['functions'];records=[]
 for start in range(0,len(functions),128):
  stem='table_'+str(start//128).zfill(3);subset=cache/(stem+'.json');subset.write_text(json.dumps(dict(rows,functions=functions[start:start+128]),indent=2)+'\n');source=cache/(stem+'.cpp')
  with (cache/(stem+'.log')).open('w')as log:subprocess.run([str(translator),'emit','--image',str(image),'--base','0x8c010000','--functions',str(subset),'--no-fold','--out',str(source)],stdout=log,stderr=log,check=True)
  native=cache/(stem+'_native.cpp');native.write_text(adapt(source.read_text()));records.append(dict(path=str(native.relative_to(ROOT)),sha256=hashlib.sha256(native.read_bytes()).hexdigest()))
 (cache/'main-tables-module.json').write_text(json.dumps(dict(original_sha256=evidence['original_sha256'],source_pointer_tables=True,minimum_observed_anchors=2,instruction_sweep=False,global_pointer_sweep=False,new_functions=len(functions),runtime_decoder=False,generated=records),indent=2)+'\n');print('Bounded original table functions:',len(functions),'units',len(records))
if __name__=='__main__':main()
