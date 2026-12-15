#!/usr/bin/env python3
"""Derive Gold's record export/import contract from the original PS2 kernels."""
from verify_record_kernels import Kernel,ROOT,BASE
import hashlib
import json
import random
import struct

def main():
    module=(ROOT/'cache/anthology/modules/X_0526.dec').read_bytes()
    digest=hashlib.sha256(module).hexdigest()
    assert digest=='38946309c1a01b3ea0c63465c12e21fdec6a178dcd67e3a12e789f26b59c20c5'
    rng=random.Random(0x5346413247);vectors=[];steps=0
    for n in range(16):
        source=rng.randbytes(0x182);export=Kernel(module)
        export.store(0x70001114,0x1000000,4);export.store(0x19E438,0x2000000,4)
        export.block(0x1005F60,source)
        steps+=export.run(BASE+0x2C9AC0,BASE+0x2C9BC0)
        saved=export.bytes(0x2001CDC,224)+export.bytes(0x2001CBA,1)
        assert saved==source[:80]+source[96:176]+source[192:256]+source[384:385]
        receiver=rng.randbytes(0x182);imp=Kernel(module)
        imp.store(0x70001114,0x1000000,4);imp.store(0x19E438,0x2000000,4)
        imp.block(0x1005F60,receiver);imp.block(0x2001CDC,saved[:224]);imp.block(0x2001CBA,saved[224:])
        steps+=imp.run(BASE+0x2C97C8,BASE+0x2C9910)
        restored=imp.bytes(0x1005F60,0x182)
        expected=saved[:80]+bytes(16)+saved[80:160]+bytes(16)+saved[160:224]+receiver[256:384]+saved[224:]+b'\0'
        assert restored==expected
        vectors.append(source+saved+receiver+restored)
    output=ROOT/'cache/tests/gold_record_vectors.bin'
    output.write_bytes(b'GLDREC01'+struct.pack('<I',len(vectors))+b''.join(vectors))
    report=dict(source_sha256=digest,cases=16,canonical_bytes=225,source_region_bytes=386,
                source_regions=[['FFDF60',80],['FFDFC0',80],['FFE020',64],['FFE0E0',2]],
                original_export_range=['4B9AC0','4B9BC0'],original_import_range=['4B97C8','4B9910'],
                original_instruction_iterations=steps,vectors_sha256=hashlib.sha256(output.read_bytes()).hexdigest(),
                scope='Original MIPS record-copy kernels; frontend persistence not yet validated')
    (ROOT/'evidence/gold_record_kernel_reference.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
