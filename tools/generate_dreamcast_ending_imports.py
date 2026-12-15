#!/usr/bin/env python3
"""Compile ending call imports proven by original PC-relative loads and JSR/JMP."""
import hashlib,json,struct,subprocess
from pathlib import Path
from build_naomi_check import ROOT
from sh4_native_adapters import adapt

def main():
 cache=ROOT/'cache/aot/dreamcast_zero3ms';image=ROOT/'cache/dreamcast/zero3ms/1ST_READ.BIN';translator=ROOT/'build/naomi_native_services/dream-translate';known=set()
 assert hashlib.sha256(image.read_bytes()).hexdigest()=='497b38ee883280be3dfc788fd2d4355ed583c1e9af84486a196bdf2b6dc4cca9'
 for p in cache.glob('*.json'):
  if p.stem.startswith('imports_ending')or p.stem=='ending-imports-discovered':continue
  try:r=json.loads(p.read_text())
  except:continue
  if isinstance(r,dict)and isinstance(r.get('functions'),list):known|={int(f['entry'],0)for f in r['functions']}
 references={}
 for path in sorted((ROOT/'cache/dreamcast/english_endings').glob('*.bin')):
  b=path.read_bytes();read=lambda a:struct.unpack_from('<H',b,a)[0]
  for i in range(0,len(b)-64,2):
   w=read(i)
   if w>>12!=13:continue
   reg=(w>>8)&15;pool=((i+4)&~3)+4*(w&255)
   if pool+4>len(b):continue
   target=struct.unpack_from('<I',b,pool)[0]
   if not 0x8c010000<=target<0x8c800000:continue
   for j in range(i+2,min(i+34,len(b)-1),2):
    w=read(j)
    if w&0xf0ff in (0x400b,0x402b):
     if (w>>8)&15==reg:references.setdefault(target,[]).append(dict(module=path.stem,source_sha256=hashlib.sha256(b).hexdigest(),load=hex(0x8c800000+i),call=hex(0x8c800000+j),literal=hex(0x8c800000+pool)))
     break
    if ((w>>8)&15)==reg or w>>12 in (10,11)or w==0x000b:break
 targets=set(references)-known;record=dict(original_main_sha256=hashlib.sha256(image.read_bytes()).hexdigest(),targets=[dict(address=hex(t),already_compiled=t in known,references=v)for t,v in sorted(references.items())]);(ROOT/'reference/dreamcast_ending_main_exports.json').write_text(json.dumps(record,indent=2)+'\n')
 result=cache/'ending-imports-discovered.json';subprocess.run([str(translator),'discover','--image',str(image),'--base','0x8c010000','--no-pointers','--no-sweep',*[v for target in sorted(targets)for v in ['--entry',hex(target)]],'--out',str(result)],check=True)
 rows=json.loads(result.read_text());functions=[r for r in rows['functions']if int(r['entry'],0)not in known];generated=[]
 for start in range(0,len(functions),128):
  stem='imports_ending_'+str(start//128).zfill(3);subset=cache/(stem+'.json');subset.write_text(json.dumps(dict(rows,functions=functions[start:start+128]),indent=2)+'\n');source=cache/(stem+'.cpp')
  with (cache/(stem+'.log')).open('w')as log:subprocess.run([str(translator),'emit','--image',str(image),'--base','0x8c010000','--functions',str(subset),'--no-fold','--out',str(source)],stdout=log,stderr=log,check=True)
  native=cache/(stem+'_native.cpp');native.write_text(adapt(source.read_text()));generated.append(dict(path=str(native.relative_to(ROOT)),sha256=hashlib.sha256(native.read_bytes()).hexdigest()))
 (cache/'ending-imports-module.json').write_text(json.dumps(dict(source_bound_ending_call_imports=True,targets=[hex(t)for t in sorted(targets)],instruction_sweep=False,runtime_decoder=False,new_functions=len(functions),generated=generated),indent=2)+'\n');print('Ending main imports:',len(functions))
if __name__=='__main__':main()
