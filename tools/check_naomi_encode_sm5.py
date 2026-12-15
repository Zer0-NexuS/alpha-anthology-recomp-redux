#!/usr/bin/env python3
"""Developer compiled-bytecode framebuffer export check, all six native formats."""
import hashlib,json
from pathlib import Path
import numpy as np
from trace_saturn_sm5 import Shader
ROOT=Path(__file__).resolve().parents[1]
def main():
    shader=Shader((ROOT/'build/naomi_recovery/encode.asm').read_text());pixels=np.fromfile(ROOT/'build/naomi_recovery/compute-3500.rgba',dtype='<u4');rows=[]
    for fmt in range(6):
        bpp=3 if fmt==2 else 4 if fmt==3 else 2;n=(640*480*bpp+3)//4
        for word in [0,1,318,319,320,321,n//3,n//2,n-1]:
            uavs={0:np.zeros(n,dtype='<u4'),1:np.zeros(n,dtype='<u4')}
            shader.run({0:pixels},word,0,uavs=uavs,constant_buffers={0:[640,480,fmt,128]},result_stride=1)
            expected=0
            for lane in range(4):
                at=word*4+lane
                if at>=640*480*bpp:continue
                p=int(pixels[at//bpp]);r=p&255;g=p>>8&255;b=p>>16&255
                if fmt==0:v=(r>>3)<<10|(g>>3)<<5|(b>>3)
                elif fmt==1:v=(r>>3)<<11|(g>>2)<<5|(b>>3)
                elif fmt==4:v=0xf000|(r>>4)<<8|(g>>4)<<4|(b>>4)
                elif fmt==5:v=(0x8000 if p>>24>=128 else 0)|(r>>3)<<10|(g>>3)<<5|(b>>3)
                else:v=b|(g<<8)|(r<<16)|(0xff000000 if fmt==3 else 0)
                expected|=((v>>((at%bpp)*8))&255)<<(lane*8)
            got=int(uavs[0][word]);rows.append(dict(format=fmt,word=word,expected=f'{expected:08x}',actual=f'{got:08x}',passed=got==expected))
    report=dict(passed=all(x['passed']for x in rows),cases=rows,bytecode_sha256=hashlib.sha256((ROOT/'cache/naomi/shaders/encode.cso').read_bytes()).hexdigest(),windows_gpu_execution=False,scope='Developer scalar cs_5_0 bytecode framebuffer export probes, all six formats')
    (ROOT/'evidence/naomi_native_gpu/sm5-encode.json').write_text(json.dumps(report,indent=2)+'\n');print('NAOMI framebuffer export:',len(rows),'probes, passed=',report['passed']);raise SystemExit(0 if report['passed']else 1)
if __name__=='__main__':main()
