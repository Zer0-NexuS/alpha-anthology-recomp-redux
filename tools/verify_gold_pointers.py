#!/usr/bin/env python3
"""Original PS2 packed-pointer kernels, independent of recovery implementation."""
from verify_training_dispatch import TrainingKernel, ROOT, BASE
import hashlib
import json
import struct

def main():
    module=(ROOT/'cache/anthology/modules/X_0526.dec').read_bytes()
    assert hashlib.sha256(module).hexdigest()=='38946309c1a01b3ea0c63465c12e21fdec6a178dcd67e3a12e789f26b59c20c5'
    mapping={int(row.split()[1],16):int(row.split()[0],16)
             for row in (ROOT/'cache/anthology/recovered_ro6/carte_image.txt').read_text().splitlines()}
    vectors=[]
    for store in (0x350DC,0x63F20,0x95B84,0x186A84):
        start=mapping[store]
        for tag in range(256):
            for address in (0x4E5340,0x4E5342,0x6BFA3C,0x782B7E):
                value=tag<<24|address
                k=TrainingKernel(module);k.store(0x70001100,value,4)
                k.run(BASE+store-20,BASE+store+4,stop_at_end=True)
                result=k.load(0x70001100,4)
                assert result==address
                # Source data range maps continuously to the native data image.
                expected=result-0x4E5340+0x7C000
                vectors.append(struct.pack('<4I',start,start+18,value,expected))
    out=ROOT/'cache/tests/gold_pointer_vectors.bin'
    out.write_bytes(b'GPTRMSK1'+struct.pack('<I',len(vectors))+b''.join(vectors))
    report=dict(source_sha256=hashlib.sha256(module).hexdigest(),cases=len(vectors),
                kernels=4,tag_values=256,addresses_per_tag=4,
                vectors_sha256=hashlib.sha256(out.read_bytes()).hexdigest(),
                scope='Original six-instruction PS2 mask kernels; native data relocation checked separately')
    (ROOT/'evidence/gold_pointer_reference.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
