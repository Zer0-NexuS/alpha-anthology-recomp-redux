#!/usr/bin/env python3
"""Original guard activation gate and actual original RNG; no mocked calls."""
from verify_training_dispatch import TrainingKernel,ROOT,sx
from itertools import product
import hashlib,json,struct

def main():
    module=(ROOT/'cache/anthology/modules/X_0253.dec').read_bytes()
    assert hashlib.sha256(module).hexdigest()=='73eb766c1107d2d830829cda2c2464cd767d3df25ccd5c9d219872a986c9cb7c'
    cases=list(product(range(10),[0,1,30,63,127,128,255],[0,1,63,64,255],[0,1,0xAA,0xFF],[0,1,0x80],[0,0x202,6],[0,1,0x55AA,0xFFFF]))
    edges=[(0,0,0,0,0,0),(1,64,0xFF,1,0x202,0xFFFF),(128,255,0xAA,0,6,0x55AA),(255,1,1,0x80,0x202,1),(30,0,0xFE,0,0,0xFFFF)]
    cases.extend((mode,*edge)for mode in range(256)for edge in edges)
    vectors=[];calls=0;active=0
    for mode,counter,frame,flags,hit,state,seed in cases:
        kernel=TrainingKernel(module);kernel.call_ranges={0x27ED60:0x27EE34}
        kernel.store(0x70001114,0x1000000,4);kernel.store(0x70001110,0x2000000,4)
        for disp,value in [(0xC126,mode),(0xC121,counter),(0xC12C,flags),(0x80,frame)]:kernel.store(0x1000000+sx(disp,16),value,1)
        kernel.store(0x200005E,hit,1);kernel.store(0x2000004,state,2);kernel.store(0x10000AE,seed,2)
        kernel.store(0x70001124,0xABCD0000,4);kernel.store(0x70001128,0xABCD0001,4)
        end=kernel.run(0x581A2C,0x581CC0,stop_at=(0x581BD8,0x581CBC));guard=int(end==0x581BD8)
        output_counter=kernel.load(0x1000000+sx(0xC121,16),1);output_flags=kernel.load(0x1000000+sx(0xC12C,16),1)
        calls+=len(kernel.calls);active+=guard
        vectors.append(struct.pack('<8BHHBBHII8x',mode,counter,flags,frame,hit,guard,len(kernel.calls),output_counter,state,seed,output_flags,0,
                                   kernel.load(0x10000AE,2),kernel.load(0x70001124,4),kernel.load(0x70001128,4)))
    data=b'TRNGATE1'+struct.pack('<II',len(vectors),32)+b''.join(vectors)
    (ROOT/'cache/tests/training_guard_gate_vectors.bin').write_bytes(data)
    result={'cases':len(vectors),'valid_modes':10,'all_256_mode_bytes_in_edge_cases':True,'original_rng_calls':calls,'direction_gate_active':active,
            'original_range':['0x581A2C','0x581BD8 / 0x581CBC'],'original_rng_range':['0x27ED60','0x27EE34'],
            'vectors_sha256':hashlib.sha256(data).hexdigest(),'scope':'Original activation gate and actual RNG values; excludes high/low detection and original CPU flag liveness'}
    (ROOT/'evidence/training_guard_gate_reference.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))

if __name__=='__main__':main()
