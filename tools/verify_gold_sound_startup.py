#!/usr/bin/env python3
"""Original PS2 Gold sound-startup vectors, including untouched shared RAM."""
from verify_training_dispatch import TrainingKernel, ROOT, BASE
import hashlib
import json
import struct


def main():
    module = (ROOT/'cache/anthology/modules/X_0526.dec').read_bytes()
    digest = hashlib.sha256(module).hexdigest()
    assert digest == '38946309c1a01b3ea0c63465c12e21fdec6a178dcd67e3a12e789f26b59c20c5'
    mapping = {}
    for row in (ROOT/'cache/anthology/recovered_ro6/carte_image.txt').read_text().splitlines():
        native, source, _ = row.split(maxsplit=2)
        mapping.setdefault(int(source, 16), int(native, 16))
    vectors = []
    for pattern in range(256):
        k = TrainingKernel(module)
        k.store(0x1A2790, 0x2000000, 4)
        for n in range(4096):
            k.store(0x200C000+n, (n*13+pattern)&255, 1)
        k.run(BASE+0xF918, BASE+0xF95C, stop_at_end=True)
        expected = bytes(k.load(0x200C000+n, 1) for n in range(4096))
        for n, value in enumerate(expected):
            assert value == ({0xFFD:0x88, 0xFFE:0, 0xFFF:0xFF}.get(n, (n*13+pattern)&255))
        vectors.append(bytes([pattern])+expected)
    target = ROOT/'cache/tests/gold_sound_startup_vectors.bin'
    # The native segment includes the following CLR.B to A5+87. Its flag result
    # is defined, so the test can check all 32 incoming CCR combinations.
    target.write_bytes(b'GLDSND01'+struct.pack('<III', len(vectors), mapping[0xF92C], mapping[0xF964]+4)+b''.join(vectors))
    report = dict(module_sha256=digest, source_range=['00F918','00F95C'],
                  vectors=len(vectors), shared_bytes_per_vector=4096,
                  native_start=mapping[0xF92C], native_end=mapping[0xF964]+4,
                  sha256=hashlib.sha256(target.read_bytes()).hexdigest())
    (ROOT/'evidence/gold_sound_startup_reference.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__ == '__main__':
    main()
