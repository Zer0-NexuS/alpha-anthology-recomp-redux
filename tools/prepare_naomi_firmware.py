#!/usr/bin/env python3
"""Validate the owner's NAOMI BIOS and extract its original RAM service image."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib

ROOT=Path(__file__).resolve().parents[1]
SHA256='d821817411834ea0e98ae48b1e2268b12e7d599630556fa5da1792c6e1a2c66f'


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--input',type=Path,default=ROOT.parent/'upload/naomi_boot.bin')
    p.add_argument('--output',type=Path,default=ROOT/'cache/naomi/firmware')
    a=p.parse_args();source=a.input
    if not source.is_file():source=a.output/'bios.bin'
    b=source.read_bytes()
    if len(b)!=0x200000 or hashlib.sha256(b).hexdigest()!=SHA256:
        raise ValueError('The verified owner-supplied NAOMI BIOS is required')
    if zlib.crc32(b)!=0xd2a1c6bf or hashlib.sha1(b).hexdigest()!='6d27d71aec4dfba98f66316ae74a1426d567698a':
        raise ValueError('Official NAOMI revision-G catalog identity differs')
    image=b[0x60000:0x67000];base=0x0c018000
    first=struct.unpack_from('<8I',image)
    if any(x&1 or x&0xffff0000!=0x0c010000 or not base<=x<base+len(image) for x in first):
        raise ValueError('Original firmware service pointers are not inside the copied image')
    observed=struct.unpack_from('<I',image,0x0a*4)[0]
    if observed!=0x0c0183a4:raise ValueError('Observed original slot 0x0A differs')
    a.output.mkdir(parents=True,exist_ok=True)
    (a.output/'bios.bin').write_bytes(b)
    (a.output/'services.bin').write_bytes(image)
    record=dict(input_library_file_id='private backup reference',
        bytes=len(b),sha256=SHA256,sha1=hashlib.sha1(b).hexdigest(),crc32='d2a1c6bf',
        identity='epr-21576g.ic27 (NAOMI Japan revision G)',
        catalog_reference='https://github.com/flyinghead/flycast/blob/master/core/hw/naomi/naomi_roms.cpp',
        original_rom_source='0xA0060000',original_ram_destination='0xAC018000',
        services_bytes=len(image),services_sha256=hashlib.sha256(image).hexdigest(),
        physical_code_base=base,first_eight_entries=list(first),observed_service_index=0x0a,
        observed_service_target=observed,scope='Owner BIOS identity and original copy/table structure; not gameplay acceptance')
    (a.output/'firmware.json').write_text(json.dumps(record,indent=2)+'\n')
    (ROOT/'evidence/naomi_firmware_input.json').write_text(json.dumps(record,indent=2)+'\n')
    print(json.dumps(record,indent=2))


if __name__=='__main__':main()
