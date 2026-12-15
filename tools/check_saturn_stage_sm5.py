#!/usr/bin/env python3
"""Trace compiled background bytecode at stage edges; not Windows GPU acceptance."""
import concurrent.futures,hashlib,json
from pathlib import Path
from trace_saturn_sm5 import Shader,capture
ROOT=Path(__file__).resolve().parents[1]
ASSEMBLY=ROOT/'build/saturn_stage_matrix/vdp2.asm'
def check(path):
    shader=Shader(ASSEMBLY.read_text());width,height,resources,pixels=capture(path,True);rows=[]
    for y in (48,100,180,200):
        for x in (0,1,7,width-1):
            rgba,steps=shader.run(resources,x,y,True);rgb=[round(max(0,min(1,c))*255)for c in rgba[:3]]
            actual=0xff000000|(rgb[0]<<16)|(rgb[1]<<8)|rgb[2];expected=pixels[y*width+x]
            delta=max(abs((actual>>s&255)-(expected>>s&255))for s in (0,8,16))
            rows.append(dict(x=x,y=y,expected=f'{expected:08x}',compiled_result=f'{actual:08x}',max_channel_delta=delta))
    return dict(path=str(path.relative_to(ROOT)),sha256=hashlib.sha256(path.read_bytes()).hexdigest(),points=rows,passed=all(r['max_channel_delta']<=1 for r in rows))
def main():
    paths=sorted((ROOT/'build/saturn_stage_matrix').glob('*/field-*.bytecode-512.shader-input'))
    if len(paths)!=66:raise ValueError('Expected both camera boundaries for 33 stages')
    with concurrent.futures.ProcessPoolExecutor(max_workers=4)as pool:rows=list(pool.map(check,paths))
    result=dict(passed=all(r['passed']for r in rows),stage_paths=33,captures=len(rows),points=sum(len(r['points'])for r in rows),windows_gpu_execution=False,scope='Private scalar execution of compiled cs_5_0 bytecode against the literal production shader reference, including left-edge pixels; no hardware/FPS claim',assembly_sha256=hashlib.sha256(ASSEMBLY.read_bytes()).hexdigest(),cases=rows)
    (ROOT/'evidence/saturn_stage_edge_sm5.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({k:v for k,v in result.items()if k!='cases'}));raise SystemExit(0 if result['passed']else 1)
if __name__=='__main__':main()
