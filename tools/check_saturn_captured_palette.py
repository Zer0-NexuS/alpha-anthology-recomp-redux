#!/usr/bin/env python3
"""Reproduce the owner GPU palette failure in scoped captured-SM5 arithmetic.

The assembly-only address correction is an experiment, never shipped DXBC.
"""
import argparse, hashlib, json, re
from pathlib import Path
from PIL import Image
from trace_saturn_sm5 import Shader, capture
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def pixel(shader,resources,x,y):
 rgba,_=shader.run(resources,x,y)
 rgb=[round(max(0,min(1,c))*255) for c in rgba[:3]]
 return 0xff000000|(rgb[0]<<16)|(rgb[1]<<8)|rgb[2]
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('assembly',type=Path);p.add_argument('captures',nargs='+',type=Path);a=p.parse_args()
 source=a.assembly.read_text();changed,n=re.subn(r'(ubfe[^\n]*), l\(9\), l\(2\),',r'\1, l(10), l(2),',source)
 if n!=22:raise ValueError('Captured shader palette-address sites changed')
 old,new=Shader(source),Shader(changed);cases=[]
 for path in a.captures:
  width,height,resources,hardware=capture(path);expected=Image.open(str(path)+'.hlsl.ppm').convert('RGB')
  if expected.size!=(width,height):raise ValueError('Expected literal HLSL output for this complete capture')
  samples=sorted({(x,y) for x in [0,32,64,80,100,160,250,320,400,450,480,511] for y in [0,24,64,100,150,200,223]})
  old_errors=new_errors=affected=0
  for x,y in samples:
   old_value=pixel(old,resources,x,y);new_value=pixel(new,resources,x,y);r,g,b=expected.getpixel((x,y));want=0xff000000|(r<<16)|(g<<8)|b
   old_errors+=old_value!=hardware[y*width+x];new_errors+=new_value!=want;affected+=hardware[y*width+x]!=want
  cases.append(dict(capture=path.name,sha256=sha(path),samples=len(samples),captured_sm5_vs_actual_gpu_errors=old_errors,address_only_experiment_vs_literal_hlsl_errors=new_errors,hardware_samples_different_from_literal_hlsl=affected))
 report=dict(passed=all(not c['captured_sm5_vs_actual_gpu_errors'] and not c['address_only_experiment_vs_literal_hlsl_errors'] for c in cases),cases=cases,assembly_sha256=sha(a.assembly),experimental_address_sites=n,shipped_binary_modified=False,new_shader_executed_on_windows=False,conclusion='Captured SM5 truncates 16-bit CRAM word addresses to the lower bank. Explicit packed-word addressing replaces the vulnerable byte helper in the new HLSL.',scope='Scoped disassembly arithmetic matched against captured hardware pixels; the new compiled shader still requires Windows GPU acceptance')
 (ROOT/'evidence/saturn_captured_palette_fault.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));raise SystemExit(0 if report['passed'] else 1)
if __name__=='__main__':main()
