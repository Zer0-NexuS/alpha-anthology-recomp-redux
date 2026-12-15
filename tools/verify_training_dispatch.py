#!/usr/bin/env python3
"""Reference vectors from the original bounded PS2 training dispatch kernel.

Test-only execution of 64-bit MIPS register semantics. Unknown instructions fail.
Stops at JALR before any handler executes; this is not a full PS2 oracle.
"""
from pathlib import Path
import hashlib
import json
import struct

ROOT=Path(__file__).resolve().parents[1]
BASE=0x1F0000
MASK=(1<<64)-1

def sx(value,bits):
    value&=(1<<bits)-1
    return value-(1<<bits) if value>>(bits-1) else value

class TrainingKernel:
    def __init__(self,module):self.module=module;self.r=[0]*32;self.memory={};self.call_ranges={};self.calls=[]
    def store(self,at,value,n):
        for i in range(n):self.memory[at+i]=value>>(i*8)&255
    def load(self,at,n):
        return sum(self.memory.get(at+i,self.module[at+i-BASE] if BASE<=at+i<BASE+len(self.module) else 0)<<(i*8) for i in range(n))
    def execute(self,pc):
        r=self.r;word=struct.unpack_from('<I',self.module,pc-BASE)[0]
        op=word>>26;s=word>>21&31;t=word>>16&31;d=word>>11&31;shift=word>>6&31;fun=word&63;imm=word&65535
        control=None
        if op==0:
            if fun==0:r[d]=sx(r[t]<<shift,32)
            elif fun==4:r[d]=sx(r[t]<<(r[s]&31),32)
            elif fun==2:r[d]=sx((r[t]&0xFFFFFFFF)>>shift,32)
            elif fun==0x3C:r[d]=r[t]<<(shift+32)
            elif fun==0x3E:r[d]=(r[t]&MASK)>>(shift+32)
            elif fun==0x3F:r[d]=sx(r[t],64)>>(shift+32)
            elif fun==0x21:r[d]=sx(r[s]+r[t],32)
            elif fun==0x2D:r[d]=r[s]+r[t] # DADDU; the common mask below wraps to64 bits.
            elif fun==0x25:r[d]=r[s]|r[t]
            elif fun==0x24:r[d]=r[s]&r[t]
            elif fun==0x26:r[d]=r[s]^r[t]
            elif fun in (8,9):control=('return',r[s]&0xFFFFFFFF)
            else:raise ValueError(f'Unsupported SPECIAL {word:08x} at {pc:x}')
        elif op==0xF:r[t]=sx(imm<<16,32)
        elif op==9:r[t]=sx(r[s]+sx(imm,16),32)
        elif op==0xA:r[t]=int(sx(r[s],64)<sx(imm,16))
        elif op==0xC:r[t]=r[s]&imm
        elif op==0xD:r[t]=r[s]|imm
        elif op==0x23:r[t]=sx(self.load((r[s]+sx(imm,16))&0xFFFFFFFF,4),32)
        elif op==0x21:r[t]=sx(self.load((r[s]+sx(imm,16))&0xFFFFFFFF,2),16)
        elif op==0x25:r[t]=self.load((r[s]+sx(imm,16))&0xFFFFFFFF,2)
        elif op==0x20:r[t]=sx(self.load((r[s]+sx(imm,16))&0xFFFFFFFF,1),8)
        elif op==0x24:r[t]=self.load((r[s]+sx(imm,16))&0xFFFFFFFF,1)
        elif op in (0x28,0x29):self.store((r[s]+sx(imm,16))&0xFFFFFFFF,r[t],1 if op==0x28 else 2)
        elif op==0x2B:self.store((r[s]+sx(imm,16))&0xFFFFFFFF,r[t],4)
        elif op==3:
            r[31]=pc+8;control=('call',((pc+4)&0xF0000000)|((word&0x3FFFFFF)<<2))
        elif op in (4,5):
            taken=(r[s]==r[t])==(op==4)
            control=('branch',pc+4+sx(imm,16)*4 if taken else pc+8)
        else:raise ValueError(f'Unsupported opcode {word:08x} at {pc:x}')
        self.r=[v&MASK for v in r];self.r[0]=0
        return control
    def run(self,start,end,stop_at_end=False,stop_at=()):
        pc=start
        for _ in range(100):
            if pc in stop_at:return pc
            if stop_at_end and pc==end:return None
            if not start<=pc<end:raise ValueError(f'Kernel escaped at {pc:x}')
            control=self.execute(pc)
            if control is None:pc+=4
            else:
                if self.execute(pc+4) is not None:raise ValueError('Branch in delay slot')
                kind,target=control
                if kind=='return':return target
                if kind=='call':
                    if target not in self.call_ranges:raise ValueError(f'Unapproved kernel call {target:x}')
                    self.calls.append(target)
                    if self.run(target,self.call_ranges[target])!=pc+8:raise ValueError('Kernel call returned to wrong address')
                    pc+=8
                else:pc=target
        raise ValueError('Kernel did not terminate')

def dispatch(module,action,adjacent):
    kernel=TrainingKernel(module)
    kernel.store(0x70001114,0x1000000,4)
    kernel.store(0x1000000+sx(0xC125,16),action,1)
    kernel.store(0x1000000+sx(0xC124,16),adjacent,1)
    return kernel.run(0x581308,0x581338)

def main():
    module=(ROOT/'cache/anthology/modules/X_0253.dec').read_bytes()
    assert hashlib.sha256(module).hexdigest()=='73eb766c1107d2d830829cda2c2464cd767d3df25ccd5c9d219872a986c9cb7c'
    program=(ROOT/'cache/anthology/recovered_ro3/program.bin').read_bytes()
    mips=struct.unpack_from('<7I',module,0x59F970-BASE)
    native=[0x92F14+v for v in struct.unpack_from('>7h',program,0x92F14)]
    mapping={}
    for line in (ROOT/'cache/anthology/recovered_ro3/carte_image.txt').read_text().splitlines():
        fields=line.split()
        if len(fields)>=2:
            try:mapping.setdefault(int(fields[1],16)+BASE,set()).add(int(fields[0],16))
            except ValueError:pass
    # PS2 compiler prologues have no recovered 68K instructions. Associate
    # each entry with its first emitted instruction, bounded to 96 bytes.
    for source,target in zip(mips,native):
        first=min(at for at in mapping if source<=at<source+96)
        assert target in mapping[first],(hex(source),hex(first),hex(target))
    vectors=[]
    for action in range(7):
        for adjacent in range(256):
            target=dispatch(module,action,adjacent);assert target==mips[action]
            vectors.append(struct.pack('<BBHII',action,adjacent,0,target,native[action]))
    data=b'TRNDSP01'+struct.pack('<I',len(vectors))+b''.join(vectors)
    (ROOT/'cache/tests/training_dispatch_vectors.bin').write_bytes(data)
    result={'cases':len(vectors),'actions':7,'adjacent_byte_values':256,'original_range':['0x581308','0x581334'],
            'module_sha256':hashlib.sha256(module).hexdigest(),'vectors_sha256':hashlib.sha256(data).hexdigest(),
            'scope':'Original MIPS dispatcher only; seven valid action selectors, not handler behavior or full training'}
    (ROOT/'evidence/training_dispatch_reference.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))

if __name__=='__main__':main()
