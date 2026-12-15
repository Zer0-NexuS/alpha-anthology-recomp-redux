#!/usr/bin/env python3
"""Compare a real native-wide SDL capture with its saved source texels.

The pinned SDL software renderer uses centered 16.16 nearest sampling
(SDL_stretch.c, SDL_SCALE_NEAREST__START/HEIGHT). Normal2x first duplicates
each native texel exactly. Every captured output pixel must match that
independent source lookup, including the first and last stage rows.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import numpy as np
from PIL import Image


def verify(capture, state):
    data=state.read_bytes()
    if data[:8]!=b'ALPHAUI3' or len(data)<48:
        raise ValueError('A current native-wide presentation save is required')
    size,pixels=struct.unpack_from('<II',data,8)
    if pixels!=384*224+512*224 or len(data)!=48+size+pixels*4 or hashlib.sha256(data[48:]).digest()!=data[16:48]:
        raise ValueError('Invalid/corrupt source presentation')
    source=np.frombuffer(data,np.uint8,offset=48+size+384*224*4).reshape(224,512,4)[:,:,:3]
    actual=np.array(Image.open(capture).convert('RGB'));height,width=actual.shape[:2]
    if width*9!=height*16:
        raise ValueError('This full-viewport check requires a 16:9 capture')
    step_x=(1024<<16)//width;step_y=(448<<16)//height
    x=(((np.arange(width,dtype=np.int64)*step_x+step_x//2)>>16)//2)
    y=(((np.arange(height,dtype=np.int64)*step_y+step_y//2)>>16)//2)
    expected=source[y[:,None],x[None,:]]
    mismatch=int(np.count_nonzero(np.any(actual!=expected,axis=-1)))
    if mismatch:raise ValueError(f'{mismatch} output pixels differ from original nearest-sampled texels')
    if (int(y[0]),int(y[-1]))!=(0,223):raise ValueError('Native stage height does not fill the output')
    return dict(capture=str(capture),state=str(state),native_canvas=[512,224],pixel_aspect=[7,9],
                output=[width,height],output_pixels_verified=width*height,unblended_native_texels=True,
                sampled_stage_rows=[0,223],top_bottom_padding_rows=0,
                sampler='Normal2x then pinned SDL centered 16.16 nearest; no internal bilinear')


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--capture',type=Path,required=True);p.add_argument('--state',type=Path,required=True)
    p.add_argument('--report',type=Path,required=True);a=p.parse_args()
    result=verify(a.capture,a.state);a.report.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))


if __name__=='__main__':main()
