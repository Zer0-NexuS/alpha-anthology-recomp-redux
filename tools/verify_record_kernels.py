#!/usr/bin/env python3
"""Generate record-copy vectors from the ORIGINAL bounded PS2 MIPS kernels.

This tiny test-only interpreter rejects every unsupported opcode. No game code
is interpreted by the shipped frontend. The kernel ranges contain no calls.
"""
from pathlib import Path
import argparse
import hashlib
import json
import random
import struct

ROOT=Path(__file__).resolve().parents[1]
BASE=0x1F0000
SIZE=174*16

def signed(v):
    v&=0xFFFFFFFF
    return v-0x100000000 if v&0x80000000 else v

class Kernel:
    def __init__(self,module):
        self.module=module;self.r=[0]*32;self.r[29]=0x600000;self.memory={};self.hi=0
    def store(self,at,value,n):
        for i in range(n):self.memory[at+i]=(value>>(i*8))&255
    def load(self,at,n):return sum(self.memory.get(at+i,0)<<(8*i) for i in range(n))
    def block(self,at,data):self.memory.update((at+i,v)for i,v in enumerate(data))
    def bytes(self,at,n):return bytes(self.memory.get(at+i,0)for i in range(n))
    def execute(self,pc):
        word=struct.unpack_from('<I',self.module,pc-BASE)[0]
        op=word>>26;s=word>>21&31;t=word>>16&31;d=word>>11&31;shift=word>>6&31;fun=word&63
        imm=word&65535;disp=imm-65536 if imm&32768 else imm;target=None
        if op==0:
            if fun==0:self.r[d]=self.r[t]<<shift
            elif fun==2:self.r[d]=self.r[t]>>shift
            elif fun==3:self.r[d]=signed(self.r[t])>>shift
            elif fun in (0x21,0x2D):self.r[d]=self.r[s]+self.r[t]
            elif fun==0x23:self.r[d]=self.r[s]-self.r[t]
            elif fun==0x10:self.r[d]=self.hi
            elif fun==0x18:self.hi=((signed(self.r[s])*signed(self.r[t]))>>32)&0xFFFFFFFF
            elif fun==0x19:self.hi=(self.r[s]*self.r[t]>>32)&0xFFFFFFFF
            else:raise ValueError(f'Unsupported SPECIAL {word:08x} at {pc:x}')
        elif op==9:self.r[t]=self.r[s]+disp
        elif op==0xF:self.r[t]=imm<<16
        elif op==0xC:self.r[t]=self.r[s]&imm
        elif op==0xD:self.r[t]=self.r[s]|imm
        elif op==0xA:self.r[t]=int(signed(self.r[s])<disp)
        elif op==0xB:self.r[t]=int(self.r[s]<(disp&0xFFFFFFFF))
        elif op in (4,5):
            taken=self.r[s]==self.r[t]
            if op==5:taken=not taken
            target=pc+4+disp*4 if taken else pc+8
        elif op in (0x20,0x24,0x23,0x21,0x25):
            value=self.load((self.r[s]+disp)&0xFFFFFFFF,4 if op==0x23 else 2 if op in (0x21,0x25) else 1)
            if op==0x20 and value&128:value-=256
            if op==0x21 and value&0x8000:value-=0x10000
            self.r[t]=value
        elif op in (0x28,0x29,0x2B):self.store((self.r[s]+disp)&0xFFFFFFFF,self.r[t],4 if op==0x2B else 2 if op==0x29 else 1)
        else:raise ValueError(f'Unsupported opcode {word:08x} at {pc:x}')
        self.r=[v&0xFFFFFFFF for v in self.r];self.r[0]=0
        return target
    def run(self,start,end):
        pc=start;steps=0
        while pc!=end:
            if not start<=pc<end:raise ValueError(f'Kernel escaped {pc:x}')
            jump=self.execute(pc)
            if jump is None:pc+=4
            else:
                if self.execute(pc+4) is not None:raise ValueError('Branch in delay slot')
                pc=jump
            steps+=1
            if steps>50000:raise ValueError('Kernel did not terminate')
        return steps

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,default=ROOT/'cache/tests/record_kernel_vectors.bin');p.add_argument('--module',choices=['ro3','ro5'],default='ro3');a=p.parse_args()
    upper=a.module=='ro5';size=(210 if upper else 174)*16;save_offset=0xF8C if upper else 0x36C
    export_start,export_end=(0x5F7EDC,0x5F7FFC) if upper else (0x57A2AC,0x57A3CC)
    import_start,import_end=(0x5F7B20,0x5F7D04) if upper else (0x579B2C,0x579D98)
    module=(ROOT/('cache/anthology/modules/X_0350.dec' if upper else 'cache/anthology/modules/X_0253.dec')).read_bytes()
    assert hashlib.sha256(module).hexdigest()==('da459df4a2fe73b4ad12253938ba10b0b1c4e8710a167566cb78423833491c8d' if upper else '73eb766c1107d2d830829cda2c2464cd767d3df25ccd5c9d219872a986c9cb7c')
    rng=random.Random(0x53464133);vectors=[];steps=0
    for case in range(16):
        source=rng.randbytes(size);export=Kernel(module);export.store(0x70001114,0x1000000,4);export.store(0x19E438,0x2000000,4)
        export.block(0x1000000-0x5C3C,source);steps+=export.run(export_start,export_end)
        saved=export.bytes(0x2000000+save_offset,size)
        for clear in (0,1):
            receiver=rng.randbytes(size);imp=Kernel(module);imp.store(0x70001114,0x1000000,4);imp.store(0x19E438,0x2000000,4)
            imp.block(0x2000000+save_offset,saved);imp.block(0x1000000-0x5C3C,receiver);imp.store(0x1000000+0xE9,clear,1)
            steps+=imp.run(import_start,import_end)
            restored=imp.bytes(0x1000000-0x5C3C,size)
            vectors.append(bytes([clear])+source+saved+receiver+restored)
    a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(b'RECVEC01'+struct.pack('<I',len(vectors))+b''.join(vectors))
    result={'cases':len(vectors),'original_mips_kernel_iterations':steps,'records_per_case':size//16,'module_sha256':hashlib.sha256(module).hexdigest(),
            'export_range':[hex(export_start),hex(export_end)],'import_range':[hex(import_start),hex(import_end)],'vector_sha256':hashlib.sha256(a.output.read_bytes()).hexdigest(),
            'scope':'Actual original MIPS instructions; bounded record-copy kernels only, not full PS2 execution'}
    (ROOT/('evidence/upper_record_kernel_reference.json' if upper else 'evidence/record_kernel_reference.json')).write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))

if __name__=='__main__':main()
