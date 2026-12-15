#!/usr/bin/env python3
"""Probe compiled SM5 bytecode against independently rendered game pixels.

Developer-only scalar bytecode execution is not linked into the player.
"""
import argparse,hashlib,json
from pathlib import Path
import numpy as np
from trace_saturn_sm5 import Shader
ROOT=Path(__file__).resolve().parents[1]
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--frame',type=int,default=3500);a=p.parse_args()
    work=ROOT/'build/naomi_recovery';capture=work/f'native_services_frames/input-{a.frame}';packet=work/f'packet-{a.frame}'
    words=lambda p:np.fromfile(p,dtype='<u4')
    resources={0:words(packet.with_suffix('.commands')),1:words(capture.with_suffix('.vram')),2:words(capture.with_suffix('.regs')),3:words(packet.with_suffix('.tiles'))}
    expected=words(work/f'compute-{a.frame}.rgba');shader=Shader((work/'draw.asm').read_text());rows=[]
    for x,y in [(0,240),(639,240),(100,40),(200,270),(280,250),(500,380),(565,430),(350,50)]:
        buffers={0:np.zeros(640*480,dtype='<u4'),1:np.zeros(640*480,dtype='<u4')}
        result,steps=shader.run(resources,x,y,uavs=buffers,constant_buffers={0:[640,480,0xffffff,0]},result_stride=640)
        actual=int(result[0]);want=int(expected[y*640+x]);delta=max(abs(((actual>>n)&255)-((want>>n)&255))for n in [0,8,16,24])
        row=dict(x=x,y=y,actual=f'{actual:08x}',expected=f'{want:08x}',max_difference=delta,steps=steps,passed=delta<=1);rows.append(row);print(json.dumps(row),flush=True)
    report=dict(passed=all(x['passed']for x in rows),frame=a.frame,cases=rows,bytecode_sha256=hashlib.sha256((ROOT/'cache/naomi/shaders/draw.cso').read_bytes()).hexdigest(),scope='Developer scalar SM5 bytecode probes against source-equivalent HLSL replay; not Windows GPU execution')
    (ROOT/f'evidence/naomi_native_gpu/sm5-{a.frame}.json').write_text(json.dumps(report,indent=2)+'\n')
    if not report['passed']:raise SystemExit(1)
if __name__=='__main__':main()
