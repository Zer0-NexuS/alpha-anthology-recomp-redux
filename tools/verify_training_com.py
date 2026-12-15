#!/usr/bin/env python3
"""Original-MIPS reference for the COM control-byte preservation condition."""
from verify_training_dispatch import TrainingKernel,ROOT,sx
import hashlib,json,random,struct

def main():
    module=(ROOT/'cache/anthology/modules/X_0253.dec').read_bytes()
    assert hashlib.sha256(module).hexdigest()=='73eb766c1107d2d830829cda2c2464cd767d3df25ccd5c9d219872a986c9cb7c'
    rng=random.Random(0x434F4D);pairs=[(0,0),(255,255),(16,16),(1,254)]+[(rng.randrange(256),rng.randrange(256))for _ in range(28)]
    vectors=[]
    for action in range(256):
        for a,b in pairs:
            kernel=TrainingKernel(module)
            for slot,at in [(0x1114,0x1000000),(0x1110,0x2000000),(0x1118,0x3000000)]:kernel.store(0x70000000+slot,at,4)
            kernel.store(0x1000000+sx(0xC125,16),action,1);kernel.store(0x2000127,a,1);kernel.store(0x3000127,b,1)
            kernel.run(0x581338,0x58137C,stop_at_end=True)
            vectors.append(bytes([action,a,b,kernel.load(0x2000127,1),kernel.load(0x3000127,1),0,0,0]))
    data=b'TRNCOM01'+struct.pack('<I',len(vectors))+b''.join(vectors)
    (ROOT/'cache/tests/training_com_vectors.bin').write_bytes(data)
    result={'cases':len(vectors),'action_byte_values':256,'control_pairs':len(pairs),'original_range':['0x581338','0x58137C'],
            'vectors_sha256':hashlib.sha256(data).hexdigest(),'scope':'Original conditional control-byte writes only; not complete COM AI behavior'}
    (ROOT/'evidence/training_com_reference.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))

if __name__=='__main__':main()
