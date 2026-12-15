#!/usr/bin/env python3
"""Compile the PUBLICITY final GPU filter program offline, with source hashes."""
from pathlib import Path
import hashlib,json,subprocess
ROOT=Path(__file__).resolve().parents[1]
sdk=Path('/tmp/alpha-naomi-graphics/sysroot');compiler=sdk/'usr/bin/glslc'
folder=ROOT/'src/publicity/shaders';work=ROOT/'build/publicity16/shaders';work.mkdir(parents=True,exist_ok=True)
import os
env=dict(os.environ,LD_LIBRARY_PATH=str(sdk/'usr/lib/x86_64-linux-gnu'))
parts=['#pragma once\nnamespace alpha::publicity::shaders {'];rows=[]
for stage in ['vert','frag']:
 source=folder/('presentation.'+stage);output=work/(stage+'.spv')
 subprocess.run([str(compiler),'-O',str(source),'-o',str(output)],env=env,check=True)
 b=output.read_bytes();parts.append('inline constexpr unsigned char '+stage+'[]={\n'+',\n'.join(','.join(map(str,b[i:i+20]))for i in range(0,len(b),20))+'\n};')
 rows.append(dict(source=str(source.relative_to(ROOT)),source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),spirv_sha256=hashlib.sha256(b).hexdigest(),bytes=len(b)))
parts.append('}\n');text='\n'.join(parts);target=folder/'precompiled.h'
if not target.exists()or target.read_text()!=text:target.write_text(text)
(ROOT/'reference/publicity_presentation_shaders.json').write_text(json.dumps(dict(compiler_sha256=hashlib.sha256(compiler.read_bytes()).hexdigest(),offline_only=True,shaders=rows),indent=2)+'\n')
print('Compiled PUBLICITY GPU presentation filters')
