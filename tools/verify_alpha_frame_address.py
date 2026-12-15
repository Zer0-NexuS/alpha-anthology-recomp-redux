#!/usr/bin/env python3
"""Derive indexed sprite-frame addresses from the original Alpha MIPS routine."""
import hashlib
import json
import struct
from verify_alpha_task_creation import AlphaKernel
from verify_training_dispatch import BASE,ROOT,sx
from verified_module import load_module

class FrameKernel(AlphaKernel):
    def execute(self,pc):
        word=struct.unpack_from('<I',self.module,pc-BASE)[0]
        if word>>26==1 and word>>16&31 in (0,1):
            taken=(sx(self.r[word>>21&31],64)>=0)==bool(word>>16&31)
            return ('branch',pc+4+sx(word&65535,16)*4 if taken else pc+8)
        return super().execute(pc)

def main():
    _,source=load_module(206);vectors=[]
    for reference in (0x8400,0x8800):
        for upper in range(256):
            for skin in range(16):
                kernel=FrameKernel(source);old=upper<<8|0xA5
                kernel.store(0x70001118,0x60A200,4)
                kernel.store(0x70001124,0xA9120000|old,4)
                kernel.store(0x60A228,reference,2)
                kernel.store(0x600000+reference+0xA2,skin,1)
                kernel.run(BASE+0xCA710,BASE+0xCA7CC)
                pointer=kernel.load(0x60A220,4)
                expected=0x4B592C+sx(((old&0xFF00)|skin)*4,16)
                if pointer!=expected:raise ValueError('Original sprite frame calculation differs')
                native=0x4A000+pointer-0x3E1BC0
                vectors.append(struct.pack('<IIII',reference,0xA9120000|old,skin,native))
    data=b'ALPFRAME'+struct.pack('<I',len(vectors))+b''.join(vectors)
    path=ROOT/'cache/tests/alpha_frame_address_vectors.bin';path.write_bytes(data)
    report=dict(source_sha256=hashlib.sha256(source).hexdigest(),source_range=['0CA710','0CA7C8'],
        cases=len(vectors),references=2,skins=16,previous_upper_byte_values=256,
        vectors_sha256=hashlib.sha256(data).hexdigest(),
        behavior='Frame pointer is table-minus-four plus signed 16-bit shifted index; previous D0 high byte is preserved',
        original_ps2_reference='evidence/alpha_ps2_reference.json')
    (ROOT/'evidence/alpha_frame_address_reference.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
