#!/usr/bin/env python3
"""Make a labelled filter reference, checking compiled SM5 sample positions.

This is a developer sampling preview, never a claim of Windows GPU execution.
"""
import hashlib,json
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw,ImageFont
from trace_saturn_sm5 import Shader
ROOT=Path(__file__).resolve().parents[1]
def main():
 out=ROOT/'evidence/naomi_patch08';out.mkdir(exist_ok=True)
 source=ROOT/'build/naomi_perf/rendered/frame-3500.rgba'
 raw=source.read_bytes();pixels=np.frombuffer(raw,dtype=np.uint8).reshape(480,640,4)
 w,h,factor=1440,1080,2
 def axis(count,size):
  p=(np.arange(count,dtype=np.float64)+.5)/count*size*factor-.5;lo=np.floor(p).astype(np.int64)
  return np.clip(lo//factor,0,size-1),np.clip((lo+1)//factor,0,size-1),p-lo
 x0,x1,wx=axis(w,640);y0,y1,wy=axis(h,480);wx=wx[None,:,None];wy=wy[:,None,None]
 top=pixels[y0[:,None],x0[None,:]].astype(float)*(1-wx)+pixels[y0[:,None],x1[None,:]]*wx
 bottom=pixels[y1[:,None],x0[None,:]].astype(float)*(1-wx)+pixels[y1[:,None],x1[None,:]]*wx
 sampled=np.rint(top*(1-wy)+bottom*wy).clip(0,255).astype(np.uint8)
 shader=Shader((ROOT/'build/naomi_perf/presentation.asm').read_text())
 texture={'width':640,'height':480,'pixels':pixels.reshape(-1,4).astype(float)/255}
 checked=[]
 for y in [0,1,17,257,539,997,1078,1079]:
  for x in [0,1,17,319,559,719,959,1279,1438,1439]:
   got,_=shader.run([],x,y,constant_buffers={0:[640,480,w,h,4,factor,0,640|(480<<16)]},textures={0:texture})
   delta=float(np.max(np.abs(np.asarray(got)*255-sampled[y,x])))
   if delta>1:raise ValueError(f'Compiled sharp filter differs at {x},{y}: {delta}')
   checked.append({'x':x,'y':y,'max_channel_difference':delta})
 canvas=Image.new('RGB',(1920,1180),'#08090c');canvas.paste(Image.fromarray(sampled).convert('RGB'),(240,100));draw=ImageDraw.Draw(canvas)
 font='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
 draw.text((24,13),'NAOMI Upper | Beta 02 Patch 08 | Sharp bilinear default',font=ImageFont.truetype(font,29),fill='white')
 draw.text((24,57),'Developer filter reference from the new native replay; Windows GPU / FPS verification pending',font=ImageFont.truetype(font,23),fill='#e1c464')
 path=out/'NAOMI_Sharp_Bilinear_Review.png';canvas.save(path)
 report={'passed':True,'default_filter':'SHARP BILINEAR','source_frame':3500,'source_sha256':hashlib.sha256(raw).hexdigest(),'compiled_shader_sha256':hashlib.sha256((ROOT/'cache/saturn/shaders/presentation.cso').read_bytes()).hexdigest(),'sm5_sample_positions':len(checked),'samples':checked,'image_sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'preview_sampling':'independent sharp sampling checked against compiled SM5','windows_gpu_execution':False}
 (out/'sharp_filter.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items()if k!='samples'}))
if __name__=='__main__':main()
