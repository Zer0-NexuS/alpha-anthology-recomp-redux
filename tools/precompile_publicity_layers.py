#!/usr/bin/env python3
"""Compile/check the CP-only layer shader and its exact embedded SPIR-V bytes."""
import argparse,hashlib,json,os,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def main():
 p=argparse.ArgumentParser();p.add_argument('--check',action='store_true');p.add_argument('--compiler',type=Path);a=p.parse_args()
 sdk=Path('/tmp/alpha-naomi-graphics/sysroot');compiler=a.compiler or sdk/'usr/bin/glslc';source=ROOT/'src/publicity/shaders/layers.frag';common=ROOT/'third_party/cps2recomp/video/shaders/common.glsl';out=ROOT/'build/publicity21/shaders/layers.spv';out.parent.mkdir(parents=True,exist_ok=True)
 env=dict(os.environ,LD_LIBRARY_PATH=str(sdk/'usr/lib/x86_64-linux-gnu'));flags=['-O','-I'+str(common.parent)]
 subprocess.run([str(compiler),*flags,str(source),'-o',str(out)],env=env,check=True)
 b=out.read_bytes();header='#pragma once\n// Generated offline by tools/precompile_publicity_layers.py.\nnamespace alpha::publicity::shaders {\ninline constexpr unsigned char layers[]={\n'+',\n'.join(','.join(map(str,b[i:i+20]))for i in range(0,len(b),20))+'\n};\n}\n'
 target=ROOT/'src/publicity/shaders/layers_precompiled.h';record=ROOT/'reference/publicity_layer_shader.json'
 meta=dict(offline_only=True,compiler_sha256=sha(compiler),flags=['-O','-Ithird_party/cps2recomp/video/shaders'],source=source.relative_to(ROOT).as_posix(),source_sha256=sha(source),common_source=common.relative_to(ROOT).as_posix(),common_sha256=sha(common),spirv_sha256=sha(out),bytes=len(b),embedded_header_sha256=hashlib.sha256(header.encode()).hexdigest(),windows_backend='SDL GPU / Vulkan')
 if a.check:
  assert target.read_text()==header,'Embedded CP layer shader is stale'
  assert json.loads(record.read_text())==meta,'CP layer shader manifest is stale'
 else:target.write_text(header);record.write_text(json.dumps(meta,indent=2)+'\n')
 print(json.dumps(dict(checked=a.check,bytes=len(b),spirv_sha256=sha(out),source_and_embedded_program_exact=True)))
if __name__=='__main__':main()
