#!/usr/bin/env python3
"""Inventory every AFS payload, decode modules, and reproduce the supplied probe."""
import hashlib
import importlib.util
import json
import mmap
from pathlib import Path
import re
import struct
import zipfile

ROOT = Path(__file__).resolve().parents[1]


def mwo3_decode(source, limit=32 * 1024 * 1024):
    output = bytearray()
    pos = mask = control = 0

    def word():
        nonlocal pos
        if pos + 2 > len(source):
            raise ValueError('Truncated MWo3 word')
        value = struct.unpack_from('<H', source, pos)[0]
        pos += 2
        return value

    while True:
        if mask == 0:
            control, mask = word(), 0x8000
        reference = bool(control & mask)
        mask >>= 1
        if not reference:
            value = word()
            if len(output) + 2 > limit:
                raise ValueError('MWo3 exceeds output limit')
            output.extend(struct.pack('<H', value))
            continue
        token = word()
        length = token >> 11
        offset = token & 0x7ff if length else token
        if not length:
            length = word()
        if offset == length == 0:
            return bytes(output)
        if length * 2 > limit - len(output):
            raise ValueError('MWo3 exceeds output limit')
        if offset == 0:
            output.extend(bytes(length * 2))
        else:
            start = len(output) - offset * 2
            if start < 0:
                raise ValueError('MWo3 back reference precedes output')
            for n in range(length * 2):
                output.append(output[start + n])


def main():
    modules = ROOT / 'cache/anthology/modules'
    modules.mkdir(parents=True, exist_ok=True)
    records = []
    with (ROOT / 'cache/anthology/X_DATA.BIN').open('rb') as f:
        with mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as data:
            if data[:4] != b'AFS\0':
                raise ValueError('AFS magic mismatch')
            count, = struct.unpack_from('<I', data, 4)
            if not 0 < count <= 4096 or 8 + 8 * count > len(data):
                raise ValueError('Invalid AFS table size')
            for index in range(count):
                offset, size = struct.unpack_from('<II', data, 8 + index * 8)
                if offset > len(data) or size > len(data) - offset:
                    raise ValueError('AFS span outside archive')
                if size and offset < 8 + 8 * count:
                    raise ValueError('AFS span overlaps table')
                payload = data[offset:offset + size]
                record = dict(index=index, offset=offset, size=size,
                              sha256=hashlib.sha256(payload).hexdigest(), head=payload[:16].hex())
                if payload[2:6] == b'MWo3':
                    decoded = mwo3_decode(payload)
                    name = re.search(rb'[A-Za-z0-9_]+\.bin', decoded[:256])
                    record.update(module_name=name[0].decode() if name else None,
                                  decoded_bytes=len(decoded), decoded_sha256=hashlib.sha256(decoded).hexdigest())
                    (modules / f'X_{index:04}.dec').write_bytes(decoded)
                records.append(record)
    original_probe = ROOT / 'third_party/Anthology_Probe'
    expected = json.loads((original_probe/'result.json').read_text(encoding='utf-8'))
    probe_path = original_probe/'probe_shared_routine.py'
    for index, key in [(253, 'base'), (350, 'upper')]:
        if records[index].get('decoded_sha256') != expected['module_sha256'][key]:
            raise ValueError(f'Probe module hash mismatch: {key}')
    base = (modules / 'X_0253.dec').read_bytes()
    upper = (modules / 'X_0350.dec').read_bytes()
    code = upper[0x4710:0x4734]
    if code != base[0x4710:0x4734]:
        raise ValueError('Shared routine differs')
    if code != bytes.fromhex('0070033c1810638c200065240000a480feff0324241883000000a3a00800e00300000000'):
        raise ValueError('Unexpected shared routine bytes')
    spec = importlib.util.spec_from_file_location('supplied_probe', probe_path)
    probe = importlib.util.module_from_spec(spec); spec.loader.exec_module(probe)
    target, slot = 0x10000, 0x70001018
    for value in range(256):
        memory = {slot + n: b for n, b in enumerate(target.to_bytes(4, 'little'))}
        memory[target + 0x20] = value
        actual, writes = probe.run(code, memory)
        expected_memory = dict(memory)
        expected_memory[target + 0x20] = value & 0xfe
        if actual != expected_memory or writes != [(target + 0x20, value & 0xfe)]:
            raise ValueError('Probe behavior mismatch')
    result = dict(status='passed', afs_entries=len(records),
                  modules=[r for r in records if 'decoded_sha256' in r],
                  probe_cases_passed=256, establishes_gameplay=False)
    (ROOT / 'evidence/anthology_afs_manifest.json').write_text(json.dumps(records, indent=2) + '\n')
    (ROOT / 'evidence/anthology_module_audit.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
