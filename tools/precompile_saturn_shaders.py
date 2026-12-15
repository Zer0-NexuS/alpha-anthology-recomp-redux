#!/usr/bin/env python3
"""Persist native Direct3D SM5 bytecode; a normal player never needs this tool."""
from pathlib import Path
import argparse,hashlib,json,os,platform,struct,subprocess,tarfile,time
import fcntl
ROOT=Path(__file__).resolve().parents[1]
NAMES={'vdp1':'Saturn sprite raster','vdp2':'Saturn background composition','presentation':'Saturn presentation','restore_canvas':'Saturn canvas reset'}
CONTRACT=b'alpha-d3d11-cs5-main-ieee-source-v2\0'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def compiler(path):
 if path.is_file():return path
 archive=ROOT/'cache/build/saturn_hlsl_compiler.tar.xz'
 with tarfile.open(archive) as t:
  m=json.load(t.extractfile('MANIFEST.json'))
  if tuple(m['libc'])!=platform.libc_ver() or m['machine']!=platform.machine():raise RuntimeError('Restore compiler on its recorded host or rebuild its pinned source')
  data=t.extractfile('vkd3d-compiler').read()
  if hashlib.sha256(data).hexdigest()!=m['executable_sha256']:raise ValueError('Compiler cache fingerprint changed')
 path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(data);path.chmod(0o755);return path

def validate(data):
 if len(data)<36 or data[:4]!=b'DXBC' or struct.unpack_from('<I',data,24)[0]!=len(data):raise ValueError('Invalid DXBC container')
 chunks=struct.unpack_from('<I',data,28)[0];code=False
 if chunks>32:raise ValueError('Invalid DXBC section count')
 for i in range(chunks):
  at=struct.unpack_from('<I',data,32+i*4)[0]
  if at+8>len(data):raise ValueError('Invalid DXBC section address')
  size=struct.unpack_from('<I',data,at+4)[0]
  if at+8+size>len(data):raise ValueError('Truncated DXBC section')
  if data[at:at+4] in [b'SHEX',b'SHDR']:
   version=struct.unpack_from('<I',data,at+8)[0]
   if version!=0x00050050:raise ValueError('Expected native cs_5_0 bytecode')
   code=True
 if not code:raise ValueError('Missing Direct3D compute program')

def compile_shaders():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--compiler',type=Path,default=ROOT/'build/vkd3d-compiler/out/vkd3d-compiler');p.add_argument('--check',action='store_true');a=p.parse_args()
 cache=ROOT/'cache/saturn/shaders';cache.mkdir(parents=True,exist_ok=True);record=cache/'manifest.json';prior=json.loads(record.read_text()) if record.exists() else {};old={r['name']:r for r in prior.get('shaders',[])};rows=[];blobs={}
 for name in NAMES:
  source=ROOT/'src/saturn/shaders'/(name+'.hlsl')
  if name in ('vdp1','vdp2'):
   from generate_saturn_d3d_shaders import adapt
   if adapt(name)[0]!=source.read_text():raise ValueError('Shared shader inputs changed. Regenerate '+source.name+' before building')
  dest=cache/(name+'.cso');key=sha(source);row=old.get(name)
  if not row or row['source_sha256']!=key or not dest.exists() or row['bytecode_sha256']!=sha(dest):
   if a.check:raise ValueError('Saved bytecode does not match '+name)
   tool=compiler(a.compiler);pending=dest.with_name(dest.name+'.'+str(os.getpid())+'.partial');begin=time.monotonic();run=subprocess.run([str(tool),'--ieee-754-fp','--strip-debug','-x','hlsl','-b','dxbc-tpf','-p','cs_5_0','-o',str(pending),str(source)],capture_output=True,text=True,env={**os.environ,'VKD3D_SHADER_DEBUG':'none'})
   if run.returncode:raise RuntimeError('SM5 compilation failed: '+name+'\n'+run.stdout+run.stderr)
   if sha(source)!=key:pending.unlink(missing_ok=True);raise ValueError('Shader input changed during compilation: '+name)
   validate(pending.read_bytes());pending.replace(dest)
   row=dict(name=name,returncode=0,seconds=time.monotonic()-begin,source_sha256=key,bytes=dest.stat().st_size,bytecode_sha256=sha(dest))
  data=dest.read_bytes();validate(data);rows.append(row);blobs[name]=(data,hashlib.sha256(CONTRACT+source.read_bytes()).digest())
 text=['// Generated native Direct3D cs_5_0 bytecode; source-bound and persistent.','#pragma once','#include <array>','#include <cstddef>','#include <cstring>','namespace alpha::saturn::precompiled {','struct Blob{const unsigned char *bytes;std::size_t size;std::array<unsigned char,32> sourceKey;};']
 for name,(data,key) in blobs.items():
  text+=['inline constexpr unsigned char '+name+'[]={']
  text += [','.join('0x%02x'%b for b in data[i:i+24])+',' for i in range(0,len(data),24)]
  text+=['};']
 text+=['inline constexpr Blob entries[]={']
 for name,(data,key) in blobs.items():text+=['{'+name+',sizeof('+name+'),{'+','.join(str(b) for b in key)+'}},']
 text+=['};','inline const Blob *find(const std::array<unsigned char,32>& key){for(const auto& b:entries)if(b.sourceKey==key)return &b;return nullptr;}','}']
 header=ROOT/'src/saturn/shaders/precompiled.h';data=('\n'.join(text)+'\n').encode()
 embedded=ROOT/'src/saturn/shaders/embedded.h'
 embedded_data=('#pragma once\nnamespace alpha::saturn::shaders {\n'+''.join('inline constexpr char '+name+'[]=R"ALPHA_SHADER('+(ROOT/'src/saturn/shaders'/(name+'.hlsl')).read_text()+')ALPHA_SHADER";\n'for name in NAMES)+'}\n').encode()
 if a.check:
  if not header.exists() or header.read_bytes()!=data:raise ValueError('Embedded bytecode header is stale')
  if not embedded.exists() or embedded.read_bytes()!=embedded_data:raise ValueError('Embedded shader source differs from the source-bound bytecode')
 else:
  if not header.exists() or header.read_bytes()!=data:header.write_bytes(data)
  if not embedded.exists() or embedded.read_bytes()!=embedded_data:embedded.write_bytes(embedded_data)
  record.write_text(json.dumps(dict(compiler='vkd3d 2.2',compiler_source_sha256=sha(ROOT/'cache/build/vkd3d-2.2.tar.xz'),ieee_754=True,profile='cs_5_0',shaders=rows),indent=2)+'\n')
  proof=dict(passed=True,programs=len(rows),embedded_source_exact=True,embedded_bytecode_exact=True,source_binding_verified=True,windows_gpu_execution=False,sources={str(p.relative_to(ROOT)):sha(p)for p in [embedded,header,*[ROOT/'src/saturn/shaders'/(name+'.hlsl')for name in NAMES]]})
  (ROOT/'evidence/saturn_precompiled_sources.json').write_text(json.dumps(proof,indent=2)+'\n')
 print(json.dumps(dict(passed=True,programs=len(rows),bytecode_bytes=sum(len(b[0]) for b in blobs.values()),source_binding_verified=True,native_direct3d_sm5=True,windows_gpu_execution=False)))
def main():
 lock=ROOT/'build/saturn_shader_compile.lock';lock.parent.mkdir(exist_ok=True)
 with lock.open('a') as stream:
  fcntl.flock(stream,fcntl.LOCK_EX);compile_shaders()
if __name__=='__main__':main()
