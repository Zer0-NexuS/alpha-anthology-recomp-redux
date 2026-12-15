#!/usr/bin/env python3
"""Check compiled GPU filter/crop math against independent image sampling."""
import hashlib,json,math
from pathlib import Path
from trace_saturn_sm5 import Shader
ROOT=Path(__file__).resolve().parents[1]
shader=Shader((ROOT/'build/vkd3d-compiler/shaders/presentation.asm').read_text());cases=[]
for canvas,intro,sourceWidth in [(512,False,512),(384,True,352),(512,True,352),(384,True,320),(512,True,320)]:
 sw=sourceWidth;sh=224;ox=(canvas-sw)//2;oy=0;outw=1440 if intro or canvas==384 else 1920;outh=1080;factor=max(1,min(8,outw//sw,outh//sh))
 pixels=[(x%31/30,y%29/28,(x+y)%17/16,1.0) for y in range(224) for x in range(canvas)]
 def fetch(x,y):return pixels[(min(sh-1,max(0,y))+oy)*canvas+min(sw-1,max(0,x))+ox]
 def lerp(a,b,t):return tuple(x+(y-x)*t for x,y in zip(a,b))
 for flags in [0,1,2,4,8]:
  constants=[canvas,224,outw,outh,flags,factor,ox|(oy<<16),sw|(sh<<16)];errors=[];samples=0
  for x in sorted({0,1,outw//8,outw//3,outw//2,outw*2//3,outw-2,outw-1}):
   for y in [0,1,27,28,101,539,997,1078,1079]:
    u,v=(x+0.5)/outw,(y+0.5)/outh
    if flags&4:
     px,py=u*sw*factor-0.5,v*sh*factor-0.5;lx,ly=math.floor(px),math.floor(py);want=lerp(lerp(fetch(lx//factor,ly//factor),fetch((lx+1)//factor,ly//factor),px-lx),lerp(fetch(lx//factor,(ly+1)//factor),fetch((lx+1)//factor,(ly+1)//factor),px-lx),py-ly)
    elif flags&8:
     px,py=min(sw-0.5,max(0.5,u*sw))-0.5,min(sh-0.5,max(0.5,v*sh))-0.5;lx,ly=math.floor(px),math.floor(py);want=lerp(lerp(fetch(lx,ly),fetch(lx+1,ly),px-lx),lerp(fetch(lx,ly+1),fetch(lx+1,ly+1),px-lx),py-ly)
    else:want=fetch(int(u*sw),int(v*sh))
    if flags&2:
     phase=(y+0.5)*sh/outh;scan=0.87-0.13*math.cos(6.28318530718*phase);vignette=1-0.12*((u*2-1)**2+(v*2-1)**2);want=tuple(c*scan*vignette*(1 if x%3==channel else 0.94) for channel,c in enumerate(want[:3]))+(1,)
    got,_=shader.run([],x,y,constant_buffers={0:constants},textures={0:{'width':canvas,'height':224,'pixels':pixels}});samples+=1
    if max(abs(a-b) for a,b in zip(got,want))>1/255:errors.append({'x':x,'y':y,'actual':got,'expected':want})
  cases.append({'canvas':canvas,'intro':intro,'crop':[ox,oy,sw,sh],'filter':flags,'samples':samples,'differences_above_one_colour_unit':len(errors),'first_differences':errors[:2]})
report={'passed':all(not row['differences_above_one_colour_unit'] for row in cases),'cases':cases,'samples':sum(row['samples'] for row in cases),'bytecode_sha256':hashlib.sha256((ROOT/'cache/saturn/shaders/presentation.cso').read_bytes()).hexdigest(),'all_user_filter_modes_checked':True,'windows_gpu_execution':False,'scope':'Compiled SM5 crop/filter math against independent nearest, sharp, bilinear and CRT sampling; full-frame 4:3 intro in either game format and unchanged non-intro'}
(ROOT/'evidence/saturn_presentation_sm5.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));raise SystemExit(0 if report['passed'] else 1)
