#!/usr/bin/env python3
"""Compile the native NAOMI D3D11 kernels and bind bytecode to source hashes."""
import argparse,hashlib,json,subprocess
from pathlib import Path
from precompile_saturn_shaders import validate
ROOT=Path(__file__).resolve().parents[1]
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--check',action='store_true');a=p.parse_args()
    cache=ROOT/'cache/naomi/shaders';cache.mkdir(parents=True,exist_ok=True);record=cache/'manifest.json';prior=json.loads(record.read_text())if record.exists()else{};manifest={};blobs={}
    sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
    tool=ROOT/'build/vkd3d-compiler/out/vkd3d-compiler'
    for name in ['draw','resolve','encode']:
        source=ROOT/f'src/naomi/shaders/{name}.hlsl';dest=cache/(name+'.cso');old=prior.get(name,{})
        if old.get('source_sha256')!=sha(source)or not dest.exists()or old.get('bytecode_sha256')!=sha(dest):
            if a.check:raise ValueError('NAOMI shader bytecode differs: '+name)
            subprocess.run([str(tool),'--ieee-754-fp','--strip-debug','-x','hlsl','-b','dxbc-tpf','-p','cs_5_0','-e','main','-o',str(dest),str(source)],check=True)
        data=dest.read_bytes();validate(data);blobs[name]=data;manifest[name]=dict(source_sha256=sha(source),bytecode_sha256=sha(dest),bytes=len(data))
    if not a.check:
        record.write_text(json.dumps(manifest,indent=2)+'\n');header=['// Generated native D3D11 compute programs; no runtime shader compiler.','#pragma once','namespace alpha::naomi::precompiled {']
        for name,data in blobs.items():header+=['inline constexpr unsigned char '+name+'[]={',*[''.join('0x%02x,'%v for v in data[i:i+24])for i in range(0,len(data),24)],'};']
        header+=['}'];(ROOT/'src/naomi/shaders/precompiled.h').write_text('\n'.join(header)+'\n')
    print(json.dumps(dict(passed=True,programs=3,source_bound=True,shader_model='cs_5_0')))
if __name__=='__main__':main()
