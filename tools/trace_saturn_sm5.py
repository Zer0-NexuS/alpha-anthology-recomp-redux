#!/usr/bin/env python3
"""Developer-only scalar trace of this captured SM5 background disassembly.

This is not a general DXBC implementation, GPU execution, or player fallback.
It distinguishes compiler output from a hardware result using captured buffers.
Instruction semantics follow Microsoft's Shader Model 5 assembly reference.
"""
import argparse,json,math,re,struct
from pathlib import Path

MASK=0xffffffff
def signed(x):return x-0x100000000 if x&0x80000000 else x
def flt(x):return struct.unpack('<f',struct.pack('<I',x&MASK))[0]
def bits(x):
 try:return struct.unpack('<I',struct.pack('<f',x))[0]
 except OverflowError:return 0xff800000 if x<0 else 0x7f800000
def split(s):
 out=[];start=depth=0
 for i,c in enumerate(s):
  if c in '([':depth+=1
  elif c in ')]':depth-=1
  elif c==',' and depth==0:out.append(s[start:i].strip());start=i+1
 out.append(s[start:].strip());return out
def literal(s):return bits(float(s)) if any(c in s.lower() for c in ('.','nan','inf')) else int(s,0)&MASK

class Shader:
 def __init__(self,text):
  self.code=[];self.icb=[];self.temp_count=64;self.arrays={'x0':7,'x1':7};collect=False
  for line_no,line in enumerate(text.splitlines(),1):
   line=line.strip().strip('\x00')
   if not line or line.startswith('//'):continue
   if line.startswith('dcl_immediateConstantBuffer'):collect=True;line=line[line.index('{')+1:]
   if collect:
    for entry in re.findall(r'\{([^{}]+)\}',line):self.icb.append([literal(s.strip()) for s in entry.split(',')])
    if line.endswith('}') and not line.endswith('},'):collect=False
    continue
   if line.startswith('dcl_temps '):self.temp_count=int(line.split()[1])
   if line.startswith('dcl_indexableTemp '):
    m=re.match(r'dcl_indexableTemp (x\d+)\[(\d+)\]',line)
    if m:self.arrays[m[1]]=int(m[2])
   if line.startswith(('dcl_','cs_')):continue
   line=re.sub(r'\s*\[precise(?:\([^]]*\))?\]','',line)
   if line.startswith('ld_structured_indexable'):line=re.sub(r'^ld_structured_indexable.*?\s(?=r\d)','ld_structured_indexable ',line)
   parts=line.split(None,1);self.code.append((parts[0],split(parts[1]) if len(parts)>1 else [],line_no))
  self.jump={};stack=[];loops=[];self.breakto={};self.continueto={}
  for pc,(op,args,n) in enumerate(self.code):
   if op.startswith('if_'):stack.append([pc,None])
   elif op=='else':stack[-1][1]=pc
   elif op=='endif':
    begin,other=stack.pop();self.jump[begin]=other+1 if other is not None else pc+1
    if other is not None:self.jump[other]=pc+1
   elif op=='loop':loops.append((pc,[]))
   elif op in ('break','breakc_nz','breakc_z','continue'):loops[-1][1].append(pc)
   elif op=='endloop':
    begin,users=loops.pop();self.jump[pc]=begin+1
    for use in users:
     self.breakto[use]=pc+1;self.continueto[use]=begin+1
  if stack or loops:raise ValueError('Unbalanced shader control flow')

 def run(self,resources,x,y,trace=False,uavs=None,constant_buffers=None,textures=None,result_stride=None):
  self.reg={f'r{i}':[0]*4 for i in range(self.temp_count)};self.reg['vThreadID']=[x,y,0,0];self.reg.update({name:[[0]*4 for _ in range(size)] for name,size in self.arrays.items()});self.loads=[]
  for name,values in (constant_buffers or {}).items():self.reg[f'cb{name}']=[list(values[i:i+4]) for i in range(0,len(values),4)]
  def index(s):
   terms=s.split('+');return sum(int(t.strip()) if t.strip().isdigit() else read(t.strip())[0] for t in terms)
  def operand(s):
   m=re.fullmatch(r'(r\d+|vThreadID|x\d|icb|cb\d+)(?:\[(.*?)\])?(?:\.([xyzw]+))?',s)
   if not m:raise ValueError('Operand: '+s)
   name,at,swizzle=m.groups();return name,index(at) if at is not None else None,swizzle or 'xyzw'
  def read(s):
   if s.startswith('l('):
    v=[literal(t.strip()) for t in s[2:-1].split(',')];return v*4 if len(v)==1 else v
   if s.startswith('-'):return [(-v)&MASK if op in ('iadd','imad','imul','ilt','ige','imin','imax') else v^0x80000000 for v in read(s[1:])]
   if s.startswith('|') and s.endswith('|'):return [v&0x7fffffff for v in read(s[1:-1])]
   name,at,sw=operand(s);v=self.icb[at] if name=='icb' else self.reg[name][at] if at is not None else self.reg[name]
   sw=(sw*4)[:4];return [v['xyzw'.index(c)] for c in sw]
  def write(s,v,sat=False):
   if s=='null':return
   name,at,sw=operand(s);dst=self.reg[name][at] if at is not None else self.reg[name]
   for c in sw:
    i='xyzw'.index(c);value=v[i]&MASK
    if sat:value=bits(max(0.0,min(1.0,flt(value))))
    dst[i]=value
  pc=steps=0;output=None;self.stores=[]
  while pc<len(self.code):
   op,a,line=self.code[pc];nxt=pc+1;steps+=1
   if steps>100000:raise RuntimeError('Shader trace step bound exceeded')
   try:
    if op.startswith('if_'):
     cond=read(a[0])[0]!=0
     if cond!=(op=='if_nz'):nxt=self.jump[pc]
    elif op=='else':nxt=self.jump[pc]
    elif op=='endloop':nxt=self.jump[pc]
    elif op in ('endif','loop'):pass
    elif op=='continue':nxt=self.continueto[pc]
    elif op=='break':nxt=self.breakto[pc]
    elif op.startswith('breakc_'):
     if (read(a[0])[0]!=0)==(op=='breakc_nz'):nxt=self.breakto[pc]
    elif op=='ret':break
    elif op=='store_uav_typed':output=[flt(v) for v in read(a[2])]
    elif op in ('ld','sample_l'):
     if textures is None:raise ValueError('Explicit developer texture data required')
     resource=int(a[2][1:a[2].index('.')]);tex=textures[resource];w,h=tex['width'],tex['height'];coord=read(a[1])
     def texel(tx,ty):return tex['pixels'][min(h-1,max(0,ty))*w+min(w-1,max(0,tx))]
     if op=='ld':values=texel(signed(coord[0]),signed(coord[1]))
     else:
      fx,fy=flt(coord[0])*w-0.5,flt(coord[1])*h-0.5;ix,iy=math.floor(fx),math.floor(fy);wx,wy=fx-ix,fy-iy;corners=[texel(ix,iy),texel(ix+1,iy),texel(ix,iy+1),texel(ix+1,iy+1)];values=[(corners[0][i]*(1-wx)+corners[1][i]*wx)*(1-wy)+(corners[2][i]*(1-wx)+corners[3][i]*wx)*wy for i in range(4)]
     write(a[0],[bits(v) for v in values])
    elif op=='sincos':
     values=read(a[2]);write(a[0],[bits(math.sin(flt(v))) for v in values]);write(a[1],[bits(math.cos(flt(v))) for v in values])
    elif op=='store_structured':
     resource=int(a[0][1:a[0].index('.')]);at=read(a[1])[0]+read(a[2])[0]//4;value=read(a[3])[0]
     if uavs is None:raise ValueError('Explicit developer UAV data required')
     uavs[resource][at]=value;self.stores.append(dict(resource=resource,element=at,value=value))
    elif op in ('ld_structured_indexable','ld_structured'):
     element=read(a[1])[0];offset=read(a[2])[0];resource=int(a[3][1:a[3].index('.')]);at=element+offset//4;data=(uavs if a[3].startswith('u') else resources)[resource];v=int(data[at]) if 0<=at<len(data) else 0;write(a[0],[v]*4)
     if trace:self.loads.append(dict(line=line,resource=resource,element=element,offset=offset,value=f'{v:08x}'))
    elif op in ('imul','udiv','swapc'):
     s=[read(t) for t in a[2:]];v0=[];v1=[]
     for i in range(4):
      if op=='imul':v=signed(s[0][i])*signed(s[1][i]);lo=v&MASK;hi=(v>>32)&MASK
      elif op=='udiv':hi,lo=(s[0][i]//s[1][i],s[0][i]%s[1][i]) if s[1][i] else (MASK,MASK)
      else:hi,lo=(s[2][i],s[1][i]) if s[0][i] else (s[1][i],s[2][i])
      v0.append(hi);v1.append(lo)
     write(a[0],v0);write(a[1],v1)
    else:
     sat=op.endswith('_sat');op=op.removesuffix('_sat');s=[read(t) for t in a[1:]];out=[]
     for i in range(4):
      u=[v[i] for v in s];v=0
      if op=='mov':v=u[0]
      elif op=='movc':v=u[1] if u[0] else u[2]
      elif op=='iadd':v=u[0]+u[1]
      elif op=='imad':v=u[0]*u[1]+u[2]
      elif op=='ineg':v=-u[0]
      elif op=='not':v=~u[0]
      elif op=='and':v=u[0]&u[1]
      elif op=='or':v=u[0]|u[1]
      elif op=='xor':v=u[0]^u[1]
      elif op=='ishl':v=u[0]<<(u[1]&31)
      elif op=='ushr':v=u[0]>>(u[1]&31)
      elif op=='ishr':v=signed(u[0])>>(u[1]&31)
      elif op in ('ubfe','ibfe'):
       width=u[0]&31;offset=u[1]&31;v=(u[2]>>offset)&((1<<width)-1)
       if op=='ibfe' and width and v&(1<<(width-1)):v-=1<<width
      elif op=='bfi':
       width=u[0]&31;offset=u[1]&31;mask=(((1<<width)-1)<<offset)&MASK;v=(u[3]&~mask)|((u[2]<<offset)&mask)
      elif op in ('ieq','ine','ilt','ige','ult','uge'):
       if op=='ieq':v=u[0]==u[1]
       elif op=='ine':v=u[0]!=u[1]
       elif op=='ilt':v=signed(u[0])<signed(u[1])
       elif op=='ige':v=signed(u[0])>=signed(u[1])
       elif op=='ult':v=u[0]<u[1]
       else:v=u[0]>=u[1]
       v=MASK if v else 0
      elif op in ('imin','imax','umin','umax'):v=(min if op.endswith('min') else max)(*([signed(t) for t in u] if op.startswith('i') else u))
      elif op in ('itof','utof'):v=bits(float(signed(u[0]) if op=='itof' else u[0]))
      elif op=='ftoi':v=int(flt(u[0])) if math.isfinite(flt(u[0])) and -2147483648<=flt(u[0])<2147483648 else 0x80000000
      elif op=='ftou':v=int(flt(u[0])) if math.isfinite(flt(u[0])) and 0<=flt(u[0])<4294967296 else MASK
      else:
       f=[flt(t) for t in u]
       if op=='add':v=bits(f[0]+f[1])
       elif op=='mul':v=bits(f[0]*f[1])
       elif op=='div':v=bits(f[0]/f[1]) if f[1] else bits(math.copysign(math.inf,f[0]*math.copysign(1.0,f[1]))) if f[0] else bits(math.nan)
       elif op=='min':v=bits(min(f))
       elif op=='max':v=bits(max(f))
       elif op=='round_ne':v=bits(float(round(f[0]))) if math.isfinite(f[0]) else u[0]
       elif op=='round_ni':v=bits(float(math.floor(f[0]))) if math.isfinite(f[0]) else u[0]
       elif op=='frc':v=bits(f[0]-math.floor(f[0]))
       elif op=='sqrt':v=bits(math.sqrt(f[0])) if f[0]>=0 else bits(math.nan)
       elif op=='log':v=bits(math.log2(f[0])) if f[0]>0 else bits(-math.inf) if f[0]==0 else bits(math.nan)
       elif op=='exp':v=bits(2.0**f[0])
       elif op=='dp2':v=bits(flt(s[0][0])*flt(s[1][0])+flt(s[0][1])*flt(s[1][1]))
       elif op in ('dp3','dp4'):v=bits(sum(flt(s[0][j])*flt(s[1][j]) for j in range(int(op[-1]))))
       elif op=='lt':v=MASK if f[0]<f[1] else 0
       elif op=='ge':v=MASK if f[0]>=f[1] else 0
       elif op=='eq':v=MASK if f[0]==f[1] else 0
       elif op=='ne':v=MASK if f[0]!=f[1] else 0
       else:raise ValueError('Unsupported captured opcode '+op)
      out.append(v&MASK)
     write(a[0],out,sat)
   except Exception as e:raise RuntimeError(f'SM5 line {line}: {self.code[pc]}') from e
   pc=nxt
  if output is None and uavs is not None:
   output=[uavs[b][y*result_stride+x] for b in [0,1]]+[0,0] if result_stride is not None else [uavs[b][bank*131072+y*512+x] for b in [0,1] for bank in [0,1]]
  if output is None:raise RuntimeError('No shader output')
  return output,steps

def capture(path,allow_reference=False):
 data=path.read_bytes()
 if data[:8]!=b'AGPUSN01' and not (allow_reference and data[:8]==b'ANATSN01'):raise ValueError('Expected actual GPU snapshot or explicitly enabled developer reference input')
 width,height=struct.unpack_from('<II',data,8);off=24;buffers=[]
 for size in [800,131072,1024,262144,262144]:buffers.append(struct.unpack_from('<'+str(size)+'I',data,off));off+=size*4
 return width,height,[buffers[i] for i in [1,2,0,3,4]],struct.unpack_from('<'+str(width*height)+'I',data,off)
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('assembly',type=Path);p.add_argument('capture',type=Path);p.add_argument('--point',action='append',default=[]);p.add_argument('--output',type=Path);a=p.parse_args()
 shader=Shader(a.assembly.read_text());width,height,resources,pixels=capture(a.capture);rows=[]
 for point in a.point or ['64,0','100,100','250,200','450,100']:
  x,y=map(int,point.split(','));rgba,steps=shader.run(resources,x,y,True);rgb=[round(max(0,min(1,c))*255) for c in rgba[:3]];actual=0xff000000|(rgb[0]<<16)|(rgb[1]<<8)|rgb[2];want=pixels[y*width+x]
  rows.append(dict(x=x,y=y,assembly_result=f'{actual:08x}',hardware=f'{want:08x}',match=actual==want,steps=steps,loads=shader.loads))
 report=dict(cases=rows,scope='Scoped scalar interpretation of captured SM5 disassembly, not GPU execution; validate against hardware samples before attributing fault')
 text=json.dumps(report,indent=2)+'\n'
 if a.output:a.output.write_text(text)
 else:print(text,end='')
if __name__=='__main__':main()
