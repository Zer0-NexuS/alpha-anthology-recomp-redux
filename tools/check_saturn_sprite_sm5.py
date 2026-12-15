#!/usr/bin/env python3
"""Trace compiled sprite sampling against the exact startup-test texture.

Developer-only SM5 arithmetic, not GPU execution or a player fallback.
"""
import argparse,json,struct,hashlib
from pathlib import Path
from trace_saturn_sm5 import Shader
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--assembly',type=Path,default=ROOT/'build/vkd3d-compiler/shaders/vdp1.asm');p.add_argument('--expect-owner-failure',action='store_true');a=p.parse_args()
shader=Shader(a.assembly.read_text());cases=[]
for role,tw,th,width in [(9,288,24,448),(7,192,22,272),(8,192,22,272),(0,16,16,16),(16,16,16,16)]:
 ram=bytearray(524288)
 for y in range(th):
  for x in range(tw):
   c=0x8000|(x&31)|(((x>>3)&31)<<5)|(((y+1)&31)<<10);at=0x2000+(y*tw+x)*2;ram[at:at+2]=c.to_bytes(2,'big')
 regs=[0]*800;regs[270]=1;op=[1,0,32,8,32+width-1,8,32+width-1,8+th-1,32,8+th-1,0x2000,tw,th,0,0xa8,0,0,1,role<<20,511,255,0,0,511,255]
 resources=[struct.unpack('<131072I',ram),regs,op,[v for _ in range(512) for v in (0,1)],[0]];uavs={i:[0]*262144 for i in range(2)};errors=[];samples=0;owner=None
 xs=sorted({x for x in [0,1,15,31,63,64,80,143,144,191,192,200,255,303,304,383,384,width-1] if x<width})
 for y in range(th):
  for x in xs:
   result,_=shader.run(resources,x+32,y+8,uavs=uavs)
   if role==9:tx=x if x<64 else 63 if x<144 else x-80 if x<304 else 223 if x<384 else x-160
   elif role==7:tx=x if x<64 else 64+((x-64)&1)if x<144 else x-80
   elif role==8:tx=x if x<128 else 127-((207-x)&1)if x<208 else x-80
   elif role==16:tx=0
   else:tx=x
   expected=0x8000|(tx&31)|(((tx>>3)&31)<<5)|(((y+1)&31)<<10);samples+=1
   if role==9 and x==0 and y==1:owner=dict(actual=f'{result[0]:04x}',expected=f'{expected:04x}',matches_owner_failure=result[0]==0x8400)
   if result[0]!=expected:errors.append(dict(x=x,y=y,actual=f'{result[0]:04x}',expected=f'{expected:04x}'))
 cases.append(dict(role=role,samples=samples,differences=len(errors),first_differences=errors[:4],owner_failure_point=owner))
if not a.expect_owner_failure:
 ram=bytearray(524288)
 for i in range(16):ram[0x1000+i*2:0x1002+i*2]=(0x8000|i|(i<<5)|(i<<10)).to_bytes(2,'big')
 for y in range(22):
  for x in range(192):
   i=1+(x+y)%7 if x>=142 else 9+((x+y)&1)if x>=16 else 11+(x//4+y)%4
   ram[0x2000+(y*192+x)//2]|=i<<(0 if x&1 else 4)
 regs=[0]*800;regs[270]=1;ops=[]
 for side in [0,1]:
  left=256 if side else -16;ops.extend([1,0,left,64,left+271,64,left+271,85,left,85,0x2000,192,22,0x200,0x888,0,0,1,((7+side)<<20)|(side^1),511,255,0,0,511,255])
 resources=[struct.unpack('<131072I',ram),regs,ops,[v for _ in range(512)for v in (0,2)],[0,1]];uavs={i:[0]*262144 for i in range(2)};errors=[];samples=0
 for y in [0,1,7,14,21]:
  for x in [0,1,17,33,34,35,47,48,49,63,64,79,80,127,128,129,175,176,206,207,239,240,255,256,271,272,383,384,400,463,464,477,478,511]:
   result,_=shader.run(resources,x,y+64,uavs=uavs)
   if x<34:i=1+(175-x+y)%7
   elif x<240:i=9+((175-x+y)&1)
   elif x<256:i=11+((255-x)//4+y)%4
   elif x<272:i=11+((x-256)//4+y)%4
   elif x<478:i=9+((x+y)&1)
   else:i=1+(x-336+y)%7
   want=0x8000|i|(i<<5)|(i<<10);samples+=1
   if result[0]!=want:errors.append(dict(x=x,y=y,actual=result[0],expected=want))
 cases.append(dict(role='both_indexed_backings',actual_game_flip_directions=True,samples=samples,differences=len(errors),first_differences=errors[:4]))
 # The native bank receives coloured meter ink. A separate unmarked source
 # draw, the transparent texel and the original outline retain their pens.
 def rgb555_ramp(colour,row,last):
  light=42*(last-row)//last
  dark=98*row//last
  return 0x8000|sum((((colour>>shift&31)*(255-light-dark)+31*light+127)//255)<<shift for shift in (0,5,10))
 for textured in (False,True):
  ram=bytearray(524288)
  ram[0x2000:0x2080]=bytes([0x4c,0xd0,0xcc,0xdd,0xcc,0xdd,0xcc,0xdd])*16
  regs=[0]*800
  regs[270]=1
  base1,base2=(0x7ed2,0x7f16) if textured else (0x03e0,0)
  errors=[]
  samples=0
  for shaded in (False,True):
   right,bottom=(55,219) if textured else (55,212)
   top=204 if textured else 207
   mode,colour=(0x0880,0x01b0) if textured else (0x08c0,0x01bd)
   op=[1,0,40,top,right,top,right,bottom,40,bottom,0x2000,16,16,colour,mode,
       base1|(base2<<16),colour,int(textured),(1<<25) if shaded else 0,511,255,0,0,511,255]
   resources=[struct.unpack('<131072I',ram),regs,op,[v for _ in range(512) for v in (0,1)],[0]]
   uavs={i:[0]*262144 for i in range(2)}
   for y in range(top,bottom+1):
    for x in (39,40,41,42,43,55,56):
     pen=(4,12,13,0,12,12,13,13,12,12,13,13,12,12,13,13)[x-40] if textured and 40<=x<=55 else 0
     if x<40 or x>right or textured and not pen:want=0
     elif not textured:want=rgb555_ramp(base1,y-top,bottom-top) if shaded else colour
     elif shaded and 207<=y<=213 and pen in (12,13):want=rgb555_ramp(base1 if pen==12 else base2,y-207,6)
     else:want=colour|pen
     result,_=shader.run(resources,x,y,uavs=uavs)
     if result[0]!=want:errors.append(dict(x=x,y=y,shaded=shaded,actual=result[0],expected=want))
     samples+=1
  cases.append(dict(role='textured_power_fill' if textured else 'flat_power_fill',samples=samples,differences=len(errors),first_differences=errors[:4]))
 # Draw the original vertical-first quads over their damage traces. The
 # outer three columns are probes for shortened fills and the timer border.
 for right_side,anchor in [(False,239),(True,272)]:
  for width in (1,2,31,206):
   direction=1 if right_side else -1
   outer=anchor+direction*(width-1)
   damage_edge=outer+direction*2
   damage_pen=0x1c3 if right_side else 0x1b3
   yellow=0x8000|29|(28<<5)
   outside=0x8000|((26<<5)|(29<<10) if right_side else 30<<5)
   swatches={0:outside,width-1:yellow}
   if width==31:
    swatches[15]=0x8000|15|((27 if right_side else 29)<<5)|((15 if right_side else 0)<<10)
   if width==206:
    swatches[103]=0x8000|15|((27 if right_side else 29)<<5)|((14 if right_side else 0)<<10)
   errors=[];samples=0
   def fill(edge,pen,flags=0):
    return [1,0,anchor,22,anchor,27,edge,27,edge,22,0,0,0,pen,0x08c0,
            int(right_side),pen,0,flags,511,255,0,0,511,255]
   for enhanced in (False,True):
    ops=fill(damage_edge,damage_pen)+fill(outer,0x1d2,(1<<26) if enhanced else 0)
    resources=[struct.unpack('<131072I',bytearray(524288)),regs,ops,[v for _ in range(512)for v in (0,2)],[0,1]]
    uavs={i:[0]*262144 for i in range(2)}
    for column in (-2,-1,*sorted(swatches),width):
     x=outer-column*direction
     for y in (21,22,24,27,28):
      if width>1 and 22<=y<=27 and column in swatches:want=swatches[column] if enhanced else 0x1d2
      elif 22<=y<=27 and (column<0 or (width==1 and column==0)):want=damage_pen
      else:want=0
      result,_=shader.run(resources,x,y,uavs=uavs)
      if result[0]!=want:errors.append(dict(x=x,y=y,enhanced=enhanced,actual=result[0],expected=want))
      samples+=1
   cases.append(dict(role='right_max_yellow_fill' if right_side else 'left_max_yellow_fill',
                     fill_width=width,samples=samples,differences=len(errors),first_differences=errors[:4]))
report=dict(passed=all(not row['differences'] for row in cases),cases=cases,compiled_sprite_samples=sum(row['samples'] for row in cases),windows_gpu_execution=False,scope='Compiled SM5 sprite arithmetic, stock HUD, and MAX yellow-fill swatches')
if a.expect_owner_failure:report['owner_failure_reproduced']=bool(cases[0]['owner_failure_point']['matches_owner_failure'])
else:report.update(bytecode_sha256=hashlib.sha256((ROOT/'cache/saturn/shaders/vdp1.cso').read_bytes()).hexdigest(),source_sha256=hashlib.sha256((ROOT/'src/saturn/shaders/vdp1.hlsl').read_bytes()).hexdigest(),assembly_sha256=hashlib.sha256(a.assembly.read_bytes()).hexdigest())
name='saturn_compiled_sprite_owner10.json' if a.expect_owner_failure else 'saturn_compiled_sprite_sampling.json';(ROOT/'evidence'/name).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
raise SystemExit(0 if report.get('owner_failure_reproduced',report['passed']) else 1)
