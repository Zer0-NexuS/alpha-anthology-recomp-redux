"""Test-only original MIPS display/ratio results; never used by a player."""
from pathlib import Path
import hashlib,json,struct
ROOT=Path(__file__).resolve().parents[1]
MASK=(1<<64)-1
HOST=0x200000;SAVE=0x210000;DONE=0xffff0000
PORTS=[0,0x20,0x70,0x80,0x90,0xa0,0xd0]
def sx(v,n):
    v&=(1<<n)-1
    return v-(1<<n) if v&(1<<(n-1)) else v
class Reference:
    def __init__(self,elf,module,fields):
        self.elf=elf;self.module=module;self.r=[0]*32;self.mem={HOST+n:0 for n in range(2048)}
        self.hi=self.lo=self.hi1=self.lo1=0;self.ports={}
        self.store(0x19e448,HOST,4);self.store(0x19e438,SAVE,4)
        for n,value in enumerate(fields):self.store(SAVE+n,value,1)
        for at,value in [(0x238,2),(0x23c,0),(0x240,640),(0x244,448),(0x248,640),
                         (0x24c,448),(0x250,0),(0x254,58),(0x258,1),(0x25c,1)]:self.store(HOST+at,value,4)
    def load(self,at,n):return sum(self.mem[at+i]<<(8*i) for i in range(n))
    def store(self,at,v,n):
        if 0x12000000<=at<0x12000100:
            assert n==8 and at-0x12000000 in PORTS
            self.ports[at-0x12000000]=v&MASK;return
        for i in range(n):self.mem[at+i]=v>>(8*i)&255
    def execute(self,pc):
        source,base=(self.module,0x1f0000) if pc>=0x1f0000 else(self.elf,0x100000-512)
        w=struct.unpack_from('<I',source,pc-base)[0];op=w>>26;s=w>>21&31;t=w>>16&31;d=w>>11&31;sa=w>>6&31;fn=w&63;imm=w&65535
        r=self.r;branch=None
        if op==0:
            if fn==0:r[d]=sx(r[t]<<sa,32)
            elif fn==2:r[d]=sx((r[t]&0xffffffff)>>sa,32)
            elif fn==3:r[d]=sx(r[t],32)>>sa
            elif fn==0x38:r[d]=r[t]<<sa
            elif fn==0x3a:r[d]=r[t]>>sa
            elif fn==0x3b:r[d]=sx(r[t],64)>>sa
            elif fn==0x3c:r[d]=r[t]<<(sa+32)
            elif fn==0x3e:r[d]=r[t]>>(sa+32)
            elif fn==0x3f:r[d]=sx(r[t],64)>>(sa+32)
            elif fn==0x21:r[d]=sx(r[s]+r[t],32)
            elif fn==0x23:r[d]=sx(r[s]-r[t],32)
            elif fn==0x2d:r[d]=r[s]+r[t]
            elif fn==0x24:r[d]=r[s]&r[t]
            elif fn==0x25:r[d]=r[s]|r[t]
            elif fn==0x2b:r[d]=int(r[s]<r[t])
            elif fn in [0x18,0x19]:
                product=sx(r[s],32)*sx(r[t],32) if fn==0x18 else(r[s]&0xffffffff)*(r[t]&0xffffffff)
                self.lo=sx(product,32)&MASK;self.hi=sx(product>>32,32)&MASK;r[d]=self.lo
            elif fn==0x10:r[d]=self.hi
            elif fn==0x12:r[d]=self.lo
            elif fn==8:branch=r[s]&0xffffffff
            else:raise ValueError(f'Unsupported original display SPECIAL {w:08x} at{pc:x}')
        elif op==0x1c and fn==0x18:
            product=sx(r[s],32)*sx(r[t],32);self.lo1=sx(product,32)&MASK;self.hi1=sx(product>>32,32)&MASK;r[d]=self.lo1
        elif op==0xf:r[t]=sx(imm<<16,32)
        elif op==9:r[t]=sx(r[s]+sx(imm,16),32)
        elif op==0xa:r[t]=int(sx(r[s],64)<sx(imm,16))
        elif op==0xc:r[t]=r[s]&imm
        elif op==0xd:r[t]=r[s]|imm
        elif op in [0x20,0x23]:r[t]=sx(self.load((r[s]+sx(imm,16))&0xffffffff,1 if op==0x20 else 4),8 if op==0x20 else 32)
        elif op in [0x2b,0x3f]:self.store((r[s]+sx(imm,16))&0xffffffff,r[t],4 if op==0x2b else 8)
        elif op in [2,3]:
            branch=((pc+4)&0xf0000000)|((w&0x3ffffff)<<2)
            if op==3:r[31]=pc+8
        elif op in [4,5]:branch=pc+4+sx(imm,16)*4 if ((r[s]==r[t])==(op==4)) else pc+8
        elif op==1 and t==1:branch=pc+4+sx(imm,16)*4 if sx(r[s],64)>=0 else pc+8
        else:raise ValueError(f'Unsupported original display instruction {w:08x} at{pc:x}')
        self.r=[v&MASK for v in r];self.r[0]=0;return branch
    def run(self,pc):
        self.r[31]=DONE
        for _ in range(2048):
            if pc in [DONE,0x103890]:return
            target=self.execute(pc)
            if target is None:pc+=4
            else:
                assert self.execute(pc+4) is None
                pc=target
        raise ValueError('Original display reference did not finish')
def main():
    elf=(ROOT/'cache/anthology/system/SLUS_213.17').read_bytes();module=(ROOT/'cache/anthology/modules/X_0526.dec').read_bytes()
    sha=lambda b:hashlib.sha256(b).hexdigest()
    assert sha(elf)=='45023320e27d6b1bfa2c1f4ebbb66aa93e5b9117650fe78d87667dbcfbf469be'
    assert sha(module)=='38946309c1a01b3ea0c63465c12e21fdec6a178dcd67e3a12e789f26b59c20c5'
    default=[0,0,0,0,100,100];cases={tuple(default)}
    for index,values in enumerate([range(-16,17),range(-16,17),range(17),range(2),range(90,101),range(90,101)]):
        for value in values:
            fields=default.copy();fields[index]=value&255;cases.add(tuple(fields))
    from itertools import product
    for fields in product([240,16],[240,16],[0,8,16],[0,1],[90,100],[90,100]):cases.add(fields)
    seed=0x163
    for _ in range(256):
        fields=[]
        for low,count in [(-16,33),(-16,33),(0,17),(0,2),(90,11),(90,11)]:
            seed=(1664525*seed+1013904223)&0xffffffff;fields.append((low+seed%count)&255)
        cases.add(tuple(fields))
    payload=[]
    for fields in sorted(cases):
        ref=Reference(elf,module,fields)
        for entry in [0x4b92a0,0x14ad50,0x149ba0]:ref.run(entry)
        payload.append(bytes(fields)+struct.pack('<7Q4I',*[ref.ports[p] for p in PORTS],*[ref.load(HOST+p,4) for p in [0x484,0x488,0x48c,0x490]]))
    blob=b'GLDDSP01'+struct.pack('<I',len(payload))+b''.join(payload)
    output=ROOT/'cache/tests/gold_display_vectors163.bin';output.write_bytes(blob)
    (output.with_suffix('.h')).write_text('#pragma once\ninline constexpr unsigned goldDisplay163Cases='+str(len(payload))+';\ninline constexpr const char* goldDisplay163Sha256="'+sha(blob)+'";\n')
    result={'cases':len(payload),'all_individual_values':True,'combined_corners_and_seeded_cases':True,'scope':'Original native display math, original GS register writes and ratio rounding; no GPU emulator/player',
            'original_ranges':['4B92A0..4B9374','14AD50..14AE68','149BA0..149F6C'],'elf_sha256':sha(elf),'module_sha256':sha(module),'vectors_sha256':sha(blob),'generator_sha256':sha(Path(__file__).read_bytes())}
    (ROOT/'reference/gold_display163.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
