#!/usr/bin/env python3
"""Generate pose-helper reference vectors from original PS2 instructions."""
from verify_training_dispatch import TrainingKernel,ROOT,sx
import hashlib
import json
import random
import struct

def main():
    module=(ROOT/'cache/anthology/modules/X_0253.dec').read_bytes()
    assert hashlib.sha256(module).hexdigest()=='73eb766c1107d2d830829cda2c2464cd767d3df25ccd5c9d219872a986c9cb7c'
    rng=random.Random(0x504F5345);inputs=[0,0xFFFF,4,8,0xFFF3]+[rng.randrange(65536)for _ in range(27)]
    vectors=[]
    for action in range(256):
        for value in inputs:
            kernel=TrainingKernel(module);kernel.store(0x70001114,0x1000000,4);kernel.store(0x70001110,0x2000000,4)
            kernel.store(0x1000000+sx(0xC125,16),action,1);kernel.store(0x200011A,value,2);kernel.r[31]=0x12345678
            assert kernel.run(0x5819A0,0x581A18)==0x12345678
            result=kernel.load(0x200011A,2)
            vectors.append(struct.pack('<BBHHH',action,0,value,result,0))
    data=b'TRNPOSE1'+struct.pack('<I',len(vectors))+b''.join(vectors)
    (ROOT/'cache/tests/training_pose_vectors.bin').write_bytes(data)
    result={'cases':len(vectors),'action_byte_values':256,'input_word_patterns':len(inputs),
            'original_range':['0x5819A0','0x581A18'],'vectors_sha256':hashlib.sha256(data).hexdigest(),
            'scope':'Original conditional pose helper only; does not validate guards, record/play or full training'}
    (ROOT/'evidence/training_pose_reference.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))

if __name__=='__main__':main()
