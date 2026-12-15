#!/usr/bin/env python3
"""Bind MAX's native Direct3D bytecode to its checked-in HLSL source."""
from pathlib import Path
import hashlib,json,subprocess,argparse
from precompile_saturn_shaders import validate
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--check',action='store_true');a=p.parse_args();cache=ROOT/'cache/max/shaders';cache.mkdir(parents=True,exist_ok=True);record=cache/'manifest.json';prior=json.loads(record.read_text())if record.exists()else{};rows=[];blobs={}
 tool=ROOT/'build/vkd3d-compiler/out/vkd3d-compiler'
 for name,filename,entry in [('draw','draw','main'),('draw_batch','draw','batchmain'),('resolve','resolve','main'),('encode','encode','main'),('decode','decode','main')]:
  source=ROOT/f'src/max/shaders/{filename}.hlsl';dest=cache/(name+'.cso');old=prior.get(name,{})
  if old.get('source_sha256')!=sha(source)or old.get('entry')!=entry or not dest.exists()or old.get('bytecode_sha256')!=sha(dest):
   if a.check:raise ValueError('Precompiled MAX program differs: '+name)
   subprocess.run([str(tool),'--ieee-754-fp','--strip-debug','-x','hlsl','-b','dxbc-tpf','-p','cs_5_0','-e',entry,'-o',str(dest),str(source)],check=True)
  data=dest.read_bytes();validate(data);blobs[name]=data;rows.append((name,dict(source_sha256=sha(source),bytecode_sha256=sha(dest),entry=entry,bytes=len(data))))
 header=['// Generated native cs_5_0 programs. No runtime shader compiler.','#pragma once','namespace alpha::max::precompiled {']
 for name,data in blobs.items():header+=['inline constexpr unsigned char '+name+'[]={',*[''.join('0x%02x,'%v for v in data[i:i+24])for i in range(0,len(data),24)],'};']
 header+=['}'];expected='\n'.join(header)+'\n';embedded=ROOT/'src/max/shaders/precompiled.h'
 if a.check:
  if not embedded.exists()or embedded.read_text()!=expected:raise ValueError('Embedded MAX bytecode header is stale')
 else:
  record.write_text(json.dumps(dict(rows),indent=2)+'\n');embedded.write_text(expected)
 print(json.dumps(dict(passed=True,programs=len(rows),source_bound=True,native_shader_model='cs_5_0')))
if __name__=='__main__':main()
