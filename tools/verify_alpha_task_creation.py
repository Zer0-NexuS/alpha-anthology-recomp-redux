#!/usr/bin/env python3
"""Derive task-slot/handler vectors from Alpha's original allocation kernel."""
import hashlib
import json
import struct
from verify_training_dispatch import TrainingKernel,BASE,ROOT,MASK,sx
from verified_module import load_module


class AlphaKernel(TrainingKernel):
    def execute(self,pc):
        word=struct.unpack_from('<I',self.module,pc-BASE)[0]
        op=word>>26;s=word>>21&31;t=word>>16&31;d=word>>11&31;imm=word&65535
        if op==0x3F:
            self.store((self.r[s]+sx(imm,16))&0xFFFFFFFF,self.r[t],8);return
        if op==0x37:
            self.r[t]=self.load((self.r[s]+sx(imm,16))&0xFFFFFFFF,8);return
        if op==0 and word&63==0x2D:
            self.r[d]=(self.r[s]+self.r[t])&MASK;self.r[0]=0;return
        return super().execute(pc)


def main():
    _,source=load_module(206);vectors=[]
    for slot in range(16):
        for n in range(64):
            kernel=AlphaKernel(source)
            payload=(n*0x0C103+0x40)&0xFFFFFFFF
            handler=BASE+0x8760+(n%8)*4
            kernel.r[29]=0x3001000
            kernel.store(0x70001114,0x608000,4)
            kernel.store(0x70001100,handler,4)
            kernel.store(0x70001124,payload,4)
            kernel.store(0x70001128,payload^0x9A35,4)
            kernel.store(0x60020C,1,2)
            kernel.store(0x600208,0x3000000,4)
            kernel.store(0x3000000,0x600000+slot*0x20,4)
            kernel.store(0x1AE448,0x3002000,4)
            kernel.store(0x300229C,64,4)
            stopped=kernel.run(BASE+0x3580,BASE+0x36B4,stop_at=(BASE+0x36AC,))
            if stopped!=BASE+0x36AC:raise ValueError('Original allocation did not reach CreateThread')
            tcb=kernel.load(0x70001104,4)
            definition=kernel.r[4]&0xFFFFFFFF
            actual_handler=kernel.load(definition+4,4)
            if tcb!=0x600000+slot*0x20 or actual_handler!=handler or kernel.load(tcb+4,4)!=handler:
                raise ValueError('Original task allocation differs')
            vectors.append(struct.pack('<IIII',slot,handler,payload,payload^0x9A35))
    data=b'ALPTASK1'+struct.pack('<I',len(vectors))+b''.join(vectors)
    out=ROOT/'cache/tests/alpha_task_creation_vectors.bin';out.write_bytes(data)
    report=dict(source_sha256=hashlib.sha256(source).hexdigest(),source_range=['003580','0036AC'],
        slots=16,payloads_per_slot=64,cases=len(vectors),vectors_sha256=hashlib.sha256(data).hexdigest(),
        conclusion='Original allocator selects its TCB through A1, independently of the D0 task payload',
        scope='Original bounded allocation through CreateThread call; no whole-PS2 scheduler claim')
    (ROOT/'evidence/alpha_task_creation_reference.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
