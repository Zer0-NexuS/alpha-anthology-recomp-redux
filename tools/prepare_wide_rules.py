#!/usr/bin/env python3
"""Fingerprint the recovered PS2 instruction sites used by the wide arena.

These are finite, statically compiled replacements, not a runtime decoder.
Continuations are AOT entries so hooks never resume through an interpreter.
"""
import hashlib
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

def ported_sites(key):
    profiles={
        'ro9':('e1a91fadc8214068c938e92673e1c74966fe0fc51bf6d1324535baeeb6bf22d9',0x786D6,0x7872A,0x78754,0x6CFD2,0x6D028,38),
        'ro5':('87a1a6cc6350ffe19d177678fd7fa533b2f62287f507e4e2f34b93ee218680ee',0x2F37C,0x2F3D0,0x2F3FA,0x52760,0x527B6,46),
        'ro6':('ab464be11a49623ca6862ed1b0dc8023d133f0c4803a42c6b13930f4adc59983',0xFA94,0xFAE2,0xFB0C,None,0x3BC88,20),
        'ro8':('b9bc7e9b309d88beed77d3bba0e8e96e2fa8c2ecdfb6b0e28c706d1a5cc83311',0x53712,0x53760,0x5378A,None,0x4B252,20),
        'ro4':('a6aa012d623a9f21403c7d292d4edc5710ae9a40fb55bd484e1719e7c405574a',0xFA94,0xFAE2,0xFB0C,None,0x3BA00,20),
    }
    identity,camera,right,left,separation,pair,expected_count=profiles[key]
    folder=ROOT/f'cache/anthology/recovered_{key}'
    program=(folder/'program.bin').read_bytes()
    if hashlib.sha256(program).hexdigest()!=identity:
        raise ValueError('Unexpected recovered program: '+key)
    rows=[(int(l[:6],16),l.split(' ',2)[2]) for l in (folder/'carte_image.txt').read_text().splitlines()]
    result={}
    def add(pc,op,expected,reg,operand,cycles):
        row=(pc,op,expected,reg,operand,cycles)
        if pc in result and result[pc]!=row:raise ValueError('Conflicting arena site: '+key)
        result[pc]=row
    add(camera,'CameraBegin','6100097c' if key in ('ro4','ro6','ro8') else '4a2db1c5',0,0 if key in ('ro4','ro6','ro8') else 0xB1C5,0)
    add(right,'RightEnd','302e0046',0,0x46,12)
    add(left,'LeftEnd','302e0044',0,0x44,12)
    # 0150 is a combat-distance rule, not a screen edge. Retain it, like
    # SFA2's original 0100/0150 D6 limits, independently of the arena width.
    if separation is not None and program[separation:separation+4]!=bytes.fromhex('0c410150'):
        raise ValueError('Original pushback-distance instruction changed')
    add(pair,'SubtractOrigin','906b0012',0,0x12,12)
    if key=='ro6':
        add(0x3BBCE,'SubtractOrigin','906b0012',0,0x12,12)
        add(0x3BC18,'Subtract','04400180',0,512,8)
    if key=='ro8':
        add(0x4B198,'SubtractOrigin','906b0012',0,0x12,12)
        add(0x4B1E2,'Subtract','04400180',0,512,8)
    if key=='ro4':
        # KeepIn's right edge is reached by its left-result branch, beyond
        # the short local viewport scanner. Preserve its collision timing.
        add(0x3BA4A,'Subtract','04400180',0,512,8)
        add(0x3BABA,'SubtractOrigin','906b0012',0,0x12,12)
        add(0x3BADE,'Subtract','04400180',0,512,8)
    for i,(pc,text) in enumerate(rows):
        source=re.match(r'SUB.W \$(0012\(A[03]\)|0292\(A5\)),D([01])$',text)
        if not source:continue
        operand,reg=source.group(1),int(source.group(2))
        op='SubtractOriginA0' if '(A0)' in operand else 'SubtractStageOrigin' if '(A5)' in operand else 'SubtractOrigin'
        displacement=0x292 if '(A5)' in operand else 0x12
        ea=0x6D if '(A5)' in operand else 0x68 if '(A0)' in operand else 0x6B
        expected=f'{0x90+2*reg:02x}{ea:02x}{displacement:04x}'
        # A camera-relative viewport test, preserving its original overscan.
        next_pc,next_text=rows[i+1]
        compare=None
        direct=re.match(rf'CMPI.W #\$180,D{reg}$',next_text)
        if direct:compare=(next_pc,0x180)
        else:
            margin=re.match(rf'ADDI.W #\$([0-9a-f]+),D{reg}$',next_text)
            if margin and int(margin.group(1),16)<=0x100:
                cmp_pc,cmp_text=rows[i+2]
                match=re.match(rf'CMPI.W #\$([0-9a-f]+),D{reg}$',cmp_text)
                if match and int(match.group(1),16)==384+2*int(margin.group(1),16):compare=(cmp_pc,int(match.group(1),16))
        if compare:
            add(pc,op,expected,reg,displacement,12)
            cmp_pc,old=compare;add(cmp_pc,'Compare',f'0c{0x40+reg:02x}{old:04x}',reg,old+128,8)
        # Original physical screen-edge routines. The held-pair's first edge
        # is explicit above; all right edges still execute their native code.
        for width_pc,width_text in rows[i+1:i+13]:
            if width_text=='SUBI.W #$180,D0':
                add(pc,op,expected,reg,displacement,12)
                add(width_pc,'Subtract','04400180',0,512,8)
                break
            if width_text.startswith('RTS'):break
    if expected_count is not None and len(result)!=expected_count:raise ValueError(f'{key} viewport audit changed: {len(result)} sites')
    return list(result.values())

def main():
    # Original PS2 routines: camera, KeepIn, KeepBothIn, held/throw corrections,
    # and camera-relative drawing/lifetime windows. Central AI/attack-distance
    # tests and fixed-size screen lookup tables deliberately keep their units.
    sites = {
        'ro3': [
            (0x25fc2, 'CameraBegin', '4a2daf85', 0, 0xaf85, 0),
            (0x26016, 'RightEnd', '302e0046', 0, 0x46, 12),
            (0x26040, 'LeftEnd', '302e0044', 0, 0x44, 12),
            (0x4806c, 'SubtractOrigin', '906b0012', 0, 0x12, 12),
            (0x48084, 'Subtract', '04400180', 0, 512, 8),
            (0x48120, 'SubtractOrigin', '906b0012', 0, 0x12, 12),
            (0x4813e, 'SubtractOrigin', '906b0012', 0, 0x12, 12),
            (0x48144, 'Subtract', '04400180', 0, 512, 8),
            (0x75ee8, 'SubtractOrigin', '906b0012', 0, 0x12, 12),
            (0x75efa, 'Subtract', '04400180', 0, 512, 8),
            (0x7885e, 'SubtractOrigin', '906b0012', 0, 0x12, 12),
            (0x78870, 'Subtract', '04400180', 0, 512, 8),
            # Shared fixed/variable NearPicture routines.
            (0x10d1c, 'SubtractOrigin', '906b0012', 0, 0x12, 12),
            (0x10d24, 'Compare', '0c400200', 0, 640, 8),
            (0x10d46, 'SubtractOrigin', '906b0012', 0, 0x12, 12),
            (0x10d4e, 'Add', '06460180', 6, 512, 8),
            (0x10d6e, 'SubtractOrigin', '906b0012', 0, 0x12, 12),
            (0x10d76, 'Compare', '0c400200', 0, 640, 8),
            # Additional per-object off-screen tests in the PS2 recovery.
            (0x31140, 'SubtractOrigin', '906b0012', 0, 0x12, 12),
            (0x31144, 'Compare', '0c400180', 0, 512, 8),
            (0x32a2c, 'SubtractOrigin', '906b0012', 0, 0x12, 12),
            (0x32a34, 'Compare', '0c400220', 0, 672, 8),
            (0x32b80, 'SubtractOrigin', '906b0012', 0, 0x12, 12),
            (0x32b88, 'Compare', '0c400220', 0, 672, 8),
            (0x33824, 'SubtractOrigin', '906b0012', 0, 0x12, 12),
            (0x3382c, 'Compare', '0c400200', 0, 640, 8),
            (0x346c0, 'SubtractOrigin', '906b0012', 0, 0x12, 12),
            (0x346c8, 'Compare', '0c400200', 0, 640, 8),
            (0x35c64, 'SubtractOrigin', '926b0012', 1, 0x12, 12),
            (0x35c6c, 'Compare', '0c410240', 1, 704, 8),
            (0x3b75c, 'SubtractOrigin', '906b0012', 0, 0x12, 12),
            (0x3b764, 'Compare', '0c400220', 0, 672, 8),
            (0x3bdea, 'SubtractOrigin', '906b0012', 0, 0x12, 12),
            (0x3bdf2, 'Compare', '0c400220', 0, 672, 8),
            (0x3dde0, 'SubtractStageOrigin', '906d0292', 0, 0x292, 12),
            (0x3dde8, 'Compare', '0c400200', 0, 640, 8),
            (0x46e88, 'SubtractOrigin', '926b0012', 1, 0x12, 12),
            (0x46e90, 'Compare', '0c410200', 1, 640, 8),
            # The original helper selects A0 from the camera-record table
            # at 0A46C0; this is a projected move's camera-relative test.
            (0x535e6, 'SubtractOriginA0', '90680012', 0, 0x12, 12),
            (0x535ea, 'Compare', '0c400180', 0, 512, 8),
            (0x7def0, 'SubtractOrigin', '906b0012', 0, 0x12, 12),
            (0x7def8, 'Compare', '0c400200', 0, 640, 8),
            (0x80b22, 'SubtractOrigin', '906b0012', 0, 0x12, 12),
            (0x80b2a, 'Compare', '0c400380', 0, 1024, 8),
        ],
    }
    sites['ro9']=ported_sites('ro9')
    sites['ro5']=ported_sites('ro5')
    sites['ro6']=ported_sites('ro6')
    sites['ro8']=ported_sites('ro8')
    sites['ro4']=ported_sites('ro4')
    # Alpha's recovered native camera and physical KeepIn/KeepBothIn. Its
    # integer origin and stage ID differ from Alpha2; use no SFA2 addresses.
    sites['ro1']=[
        (0x7A8C,'CameraBegin','61000440',0,0,0),
        (0x7ADA,'RightEnd','302e0046',0,0x46,12),
        (0x7B04,'LeftEnd','302e0044',0,0x44,12),
        (0x10D50,'SubtractStageOrigin','906d0292',0,0x292,12),
        (0x10D9C,'Subtract','04400180',0,512,8),
        (0x10E08,'SubtractStageOrigin','906d0292',0,0x292,12),
        (0x10E26,'SubtractStageOrigin','906d0292',0,0x292,12),
        (0x10E2C,'Subtract','04400180',0,512,8),
        (0x66B6,'Add','06400040',0,128,8),
        (0x66BA,'Compare','0c400200',0,640,8),
        (0x6712,'Add','06400040',0,128,8),
        (0x6716,'Compare','0c400200',0,640,8),
    ]
    out = ['// Generated by tools/prepare_wide_rules.py; exact recovered instructions.',
           '#pragma once', 'namespace alpha::arena {']
    report = {}
    for key, rows in sites.items():
        program = (ROOT / f'cache/anthology/recovered_{key}/program.bin').read_bytes()
        lines = (ROOT / f'cache/anthology/recovered_{key}/carte_image.txt').read_text().splitlines()
        mapping = {int(l[:6], 16): l for l in lines if len(l) > 15 and l[6] == ' '}
        report[key] = {'program_sha256': hashlib.sha256(program).hexdigest(), 'sites': []}
        out.append(f'inline constexpr Site {key}Sites[] = {{')
        entries = set()
        for pc, op, expected, reg, operand, cycles in sorted(rows):
            actual = program[pc:pc+4].hex()
            if actual != expected:
                raise ValueError(f'{key} {pc:06x}: expected {expected}, found {actual}')
            out.append(f' {{0x{pc:06X},0x{expected.upper()},Op::{op},{reg},{operand},{cycles}}},')
            entries.update((pc, pc+4))
            report[key]['sites'].append({'pc': f'{pc:06x}', 'original': mapping[pc],
                                        'bytes': expected, 'operation': op, 'operand': operand})
        # Keep the first development build's extra continuation PCs available
        # to old snapshots. No runtime hook is installed here: the original
        # 336-unit combat-distance comparison executes unchanged in both modes.
        legacy={'ro3':0x480CA,'ro5':0x52760,'ro9':0x6CFD2}.get(key)
        if legacy is not None:
            entries.update((legacy,legacy+4))
            report[key]['preserved_original_distance']=mapping[legacy]
        out.append('};')
        (ROOT / f'src/wide_{key}_hooks.txt').write_text(''.join(f'{v:06X}\n' for v in sorted(entries)))
    out.append('}')
    (ROOT / 'src/wide_sites.h').write_text('\n'.join(out)+'\n')
    (ROOT / 'evidence/wide_instruction_sites.json').write_text(json.dumps(report, indent=2)+'\n')
    print('Fingerprinted wide arena sites:', {k: len(v) for k, v in sites.items()})

if __name__ == '__main__':
    main()
