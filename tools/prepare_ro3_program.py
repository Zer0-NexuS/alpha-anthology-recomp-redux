#!/usr/bin/env python3
"""Prepare the exact corrected instruction image used for native generation.

The pinned upstream translator and the retained recovery output stay unchanged.
The frontend applies the same fingerprinted correction after hashing source data.
"""
import hashlib
import json
import re
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]

def verified_callbacks(source):
    record=json.loads((ROOT/'reference/ro3_verified_callback_families.json').read_text())
    assert hashlib.sha256(source).hexdigest()==record['original_program_sha256']
    recovered={int(line.split()[0],16)for line in (ROOT/'cache/anthology/recovered_ro3/carte_image.txt').read_text().splitlines()if re.match(r'^[0-9a-f]{6} ',line)}
    entries=set()
    for row in record['families']:
        begin,end,stride=row['begin'],row['end'],row['stride']
        assert stride==8 and hashlib.sha256(source[begin:end]).hexdigest()==row['sha256']
        for pc in range(begin,end,stride):
            code=source[pc:pc+8]
            assert pc in recovered and pc+6 in recovered
            assert code[:3]==bytes.fromhex('1d7c00') and code[4:6]in[bytes.fromhex('032a'),bytes.fromhex('032d')]and code[6:]==bytes.fromhex('4e75')
            entries.add(pc)
    return entries

def prepare(source):
    if hashlib.sha256(source).hexdigest()!='31181f6a6b8ca1fef3c6117113511dd3de42c31818d2942994ebbd7bb44c5598':
        raise ValueError('Unexpected original recovered program')
    if source[0x92F00:0x92F08]!=bytes.fromhex('2f071e2dc1254887'):
        raise ValueError('Unexpected recovered training dispatcher')
    result=bytearray(source);result[0x92F05]=0x24
    assert result[0x93038:0x9303E]==bytes.fromhex('006c0004011a')
    result[0x93038:0x9303E]=bytes.fromhex('4ef900e00000')
    return bytes(result)

def main():
    folder=ROOT/'cache/anthology/recovered_ro3'
    source=(folder/'program.bin').read_bytes();corrected=prepare(source)
    (folder/'program_native.bin').write_bytes(corrected)
    # Only the project-owned external program map is used for added code.
    # Original extension occupies A04000..A73D34; E00000 is outside it.
    header=(ROOT/'src/ro3_program.h').read_text()
    body=header.split('trainingPoseCode{',1)[1].split('};',1)[0]
    helper=bytes(int(v,16)for v in re.findall(r'0x([0-9A-Fa-f]{2})',body))
    assert len(helper)==36
    extension=(folder/'ext_a04000.bin').read_bytes();assert len(extension)==458036
    image=bytearray(b'\xFF'*(0xE00000+len(helper)))
    image[:len(corrected)]=corrected;image[0xA04000:0xA04000+len(extension)]=extension;image[0xE00000:]=helper
    (folder/'program_aot.bin').write_bytes(image)
    entries={int(v,16)for v in (folder/'entries_complete.txt').read_text().split()}
    entries|=verified_callbacks(source)
    observed=ROOT/'reference/ro3_observed_entries.txt'
    for line in observed.read_text().splitlines():
        value=line.split('#',1)[0].strip()
        if value:entries.add(int(value,16))
    # This old block is bypassed by the correction, but may be a saved PC
    # in an earlier prototype. Retain its original RTS for continuation.
    entries.add(0x93046)
    (folder/'entries_native.txt').write_text(''.join(f'{v:06x}\n'for v in sorted(entries)))
    record={'source_sha256':hashlib.sha256(source).hexdigest(),'native_sha256':hashlib.sha256(corrected).hexdigest(),
            'changed_bytes':sum(a!=b for a,b in zip(source,corrected)),
            'instruction':'0x092F02: MOVE.B C125(A5),D7 -> C124(A5),D7',
            'original_instruction':'0x581310: LB v0,C125(v0); CPS2 byte address = host address XOR 1',
            'pose_helper_address':'0xE00000','pose_helper_bytes':len(helper),
            'aot_image_sha256':hashlib.sha256(image).hexdigest(),
            'scope':'Training action operand and conditional pose helper; not complete training semantics'}
    (ROOT/'evidence/training_program_correction.json').write_text(json.dumps(record,indent=2)+'\n')
    print(json.dumps(record,indent=2))

if __name__=='__main__':main()
