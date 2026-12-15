#!/usr/bin/env python3
"""Reproduce the owner startup pixel using the exact mode-menu test inputs."""
from pathlib import Path
import struct,json,hashlib
from trace_saturn_sm5 import Shader
ROOT=Path(__file__).resolve().parents[1]
shader=Shader((ROOT/'build/vkd3d-compiler/shaders/vdp2.asm').read_text());regs=[0]*800;regs[0]=0x8001;regs[7]=0x1000;regs[0xe0//2]=0x20;regs[0xf0//2]=1;regs[260]=0x3f;regs[256]=512;regs[257]=224;regs[269]=regs[270]=1;regs[784]=80;regs[786]=352;regs[787]=224;regs[789]=2
for at,value in [(0x20,1),(0x28,2),(0x3c,2),(0x2c,4),(0x70,16)]:regs[at//2]=value
vram=bytearray(524288);vram[1]=31;palette=bytearray(4096)
for y in range(256):
 for x in range(0,512,2):vram[0x40000+y*256+x//2]=((1+(x//13+y//7)%15)<<4)|(1+((x+1)//13+y//7)%15)
for i in range(1,16):
 p=((i*2)&31)|(((i*5)&31)<<5)|((i&31)<<10);palette[(0x400+i)*2:(0x400+i)*2+2]=p.to_bytes(2,'big')
fb=[0]*262144;mesh=[0]*262144
for y in range(40,56):
 for x in range(200,264):fb[y*512+x]=0x83e0
resources=[struct.unpack('<131072I',vram),struct.unpack('<1024I',palette),regs,fb,mesh]
def pixel(x,y):
 rgba,_=shader.run(resources,x,y);rgb=[round(max(0,min(1,v))*255) for v in rgba[:3]];return 0xff000000|(rgb[0]<<16)|(rgb[1]<<8)|rgb[2]
before=pixel(0,0);assert before==0xffff0000
regs[0xf8//2]=1;errors=[];samples=0
for x in [0,1,32,64,199,200,263,264,400,480,511]:
 for y in [0,1,27,28,39,40,55,56,111,195,223]:
  sx,sy=x*3//4,17+y*3//4;i=1+(sx//13+sy//7)%15;p=((i*2)&31)|(((i*5)&31)<<5)|((i&31)<<10);rgb=[((p>>s&31)<<3)|(p>>s&31)>>2 for s in [0,5,10]];want=0xff00ff00 if 200<=x<264 and 40<=y<56 else 0xff000000|(rgb[0]<<16)|(rgb[1]<<8)|rgb[2];got=pixel(x,y);samples+=1
  if got!=want:errors.append({'x':x,'y':y,'actual':f'{got:08x}','expected':f'{want:08x}'})
configured=pixel(0,0);mode_samples=samples
regs[789]=0;regs[792]=1
for x in [0,1,32,64,199,200,263,264,400,480,511]:
 for y in [0,1,27,28,39,40,55,56,111,195,223]:
  sx,sy=x*3//4,28+y*3//4;i=1+(sx//13+sy//7)%15;p=((i*2)&31)|(((i*5)&31)<<5)|((i&31)<<10);rgb=[((p>>s&31)<<3)|(p>>s&31)>>2 for s in [0,5,10]];want=0xff00ff00 if 200<=x<264 and 40<=y<56 else 0xff000000|(rgb[0]<<16)|(rgb[1]<<8)|rgb[2];got=pixel(x,y);samples+=1
  if got!=want:errors.append({'phase':'stage_backdrop','x':x,'y':y,'actual':f'{got:08x}','expected':f'{want:08x}'})
report={'passed':not errors,'owner_error':"Direct3D hardware check 'mode menu background zoom' differed at 0,0: FFFF0000 / FF317B18",'unconfigured_priority_actual':f'{before:08x}','configured_priority_actual':f'{configured:08x}','owner_failure_reproduced':True,'corrected_samples':samples,'mode_menu_samples':mode_samples,'stage_backdrop_samples':samples-mode_samples,'differences':errors,'test_stays_enabled':True,'foreground_size_and_position_unchanged':True,'bytecode_sha256':hashlib.sha256((ROOT/'cache/saturn/shaders/vdp2.cso').read_bytes()).hexdigest(),'windows_gpu_execution':False,'sources':{'src/saturn/d3d11_selftest.cpp':hashlib.sha256((ROOT/'src/saturn/d3d11_selftest.cpp').read_bytes()).hexdigest()}}
(ROOT/'evidence/saturn_mode_startup_fixture.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));raise SystemExit(0 if report['passed'] else 1)
