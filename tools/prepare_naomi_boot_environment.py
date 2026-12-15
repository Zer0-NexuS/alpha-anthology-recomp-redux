#!/usr/bin/env python3
"""Verify and extract observed BIOS-prepared data for the bounded native diagnostic."""
import hashlib
import json
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]

def main():
    source=ROOT/'cache/oracle/naomi'
    record=json.loads((source/'reference.json').read_text())
    if record['bios_replacement'] or not record['fixture_only']:
        raise ValueError('Original BIOS reference fixture required')
    bios=json.loads((ROOT/'cache/naomi/firmware/firmware.json').read_text())
    if record['bios_sha256']!=bios['sha256']:
        raise ValueError('Reference firmware identity differs')
    for name,row in record['files'].items():
        b=(source/name).read_bytes()
        if len(b)!=row['bytes'] or hashlib.sha256(b).hexdigest()!=row['sha256']:
            raise ValueError('Original reference fixture differs: '+name)
    before=(source/'frame600_services.bin').read_bytes()
    loaded=(source/'entry_visible_services.bin').read_bytes()
    services=(ROOT/'cache/naomi/firmware/services.bin').read_bytes()
    if loaded[:0x7000]!=services:raise ValueError('Original RAM service code differs')
    image=ROOT/'cache/naomi/upper/game_0_8c021000.bin'
    if (source/'entry_code.bin').read_bytes()!=image.read_bytes()[:128]:
        raise ValueError('Loaded original entry prefix differs')
    regions=[]
    for address,size in [(0x0c01f000,68),(0x0c01f100,20)]:
        offset=address-0x0c018000;b=loaded[offset:offset+size]
        if len(b)!=size or b!=before[offset:offset+size]:
            raise ValueError('BIOS data changed across the original boot observations')
        path=ROOT/'cache/naomi/firmware'/f'service_data_{address:08x}.bin'
        path.write_bytes(b)
        regions.append(dict(address=hex(address),bytes=size,sha256=hashlib.sha256(b).hexdigest()))
    report=dict(scope='Original-BIOS boot-data fixture for development-only native bring-up, not a complete BIOS state restore or a shipping settings implementation.',
                regions=regions,reference='evidence/naomi_original_bios_reference.json',
                original_service_code_preloaded=False,guest_code_patched=False)
    (ROOT/'evidence/naomi_boot_environment.json').write_text(json.dumps(report,indent=2)+'\n')
    print('Verified original BIOS-prepared 68-byte and 20-byte service data; no service code preloaded.')

if __name__=='__main__':main()
