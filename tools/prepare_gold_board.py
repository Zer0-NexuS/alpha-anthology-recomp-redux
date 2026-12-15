#!/usr/bin/env python3
"""Decode Gold's own Anthology resources for isolated native bring-up.

Every container tile is required to decode; no missing tile is silently skipped.
The menu's original load record selects e250/e251 for sound, not e532/e533.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys
import zlib
import numpy as np

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'third_party/hsfa/src/hsfa'))
import anthgfx
import mwo3_codec


def packed(pixels):
    p=np.asarray(pixels,dtype=np.uint8).reshape(-1,2,8)
    result=np.stack([np.packbits((p>>bit)&1,axis=-1)[...,0] for bit in range(4)],axis=-1).astype(np.uint8)
    # Inverse bit-plane check covers every decoded pixel, including transparent.
    inverse=np.zeros_like(p)
    for bit in range(4):
        inverse |= np.unpackbits(result[...,bit,None],axis=-1).astype(np.uint8)<<bit
    if not np.array_equal(inverse,p):raise ValueError('Gold graphics packing changed pixels')
    return result.tobytes()


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path,default=ROOT/'build/runtime/alpha2gold')
    args=parser.parse_args();out=args.output.resolve();out.mkdir(parents=True,exist_ok=True)
    tables=out/'tables';tables.mkdir(exist_ok=True)
    recovery=ROOT/'cache/anthology/recovered_ro6'
    program=(recovery/'program.bin').read_bytes()
    if hashlib.sha256(program).hexdigest()!='ab464be11a49623ca6862ed1b0dc8023d133f0c4803a42c6b13930f4adc59983':raise ValueError('Gold recovered program changed')
    if (recovery/'ext_liste.txt').read_text().strip():raise ValueError('Unexpected Gold external program sections')
    (out/'program.bin').write_bytes(program)
    # Gold's recovery explicitly has no external sections. Retain the common
    # asset interface's unused FF bus reservation without borrowing a title.
    (out/'program_extra.bin').write_bytes(b'\xff'*0x500000)
    records={r['index']:r for r in json.loads((ROOT/'evidence/anthology_afs_manifest.json').read_text())}
    provenance={}
    def source(index):
        r=records[index]
        with (ROOT/'cache/anthology/X_DATA.BIN').open('rb') as f:
            f.seek(r['offset']);data=f.read(r['size'])
        if len(data)!=r['size'] or hashlib.sha256(data).hexdigest()!=r['sha256']:
            raise ValueError(f'Gold input e{index} changed')
        provenance[index]=dict(bytes=len(data),sha256=r['sha256'])
        return data
    # Check the actual original menu record rather than trusting another game's
    # sound or resource profile. The source menu module is independently hashed.
    menu=(ROOT/'cache/anthology/modules/X_0203.dec').read_bytes()
    if hashlib.sha256(menu).hexdigest()!=records[203]['decoded_sha256']:
        raise ValueError('Menu identity changed')
    row=struct.unpack_from('<45I',menu,0x13A14)
    expected={0:(3,527),1:(2,529),2:(3,530),3:(3,531),5:(3,535),8:(1,250),9:(1,251)}
    for slot,(kind,index) in expected.items():
        if row[5+slot*3]!=(index<<16)|kind:raise ValueError('Gold load record changed')
    if row[3]!=526:raise ValueError('Gold menu record identity changed')
    graphics=bytearray(b'\xff')*0x4000000
    checked_tiles=checked_pixels=0
    for index,base in [(527,0),(530,0x800000),(531,0x1000000),(535,0x3A00000)]:
        data=source(index);records_=anthgfx.records(data)
        decoded=anthgfx.tiles(data)
        if len(decoded)!=sum(n for _,_,n,_ in records_):
            raise ValueError(f'Gold container e{index} has undecoded tiles')
        mapping=[]
        for kind,code,pixels in decoded:
            if kind!=(2 if index==535 else 1):raise ValueError('Unexpected Gold tile size')
            width=32 if kind==2 else 16
            if pixels is None:pixels=np.full((width,width),15,dtype=np.uint8)
            encoded=packed(pixels)
            at=base+code*len(encoded)
            if at+len(encoded)>len(graphics):raise ValueError('Gold graphics overflow')
            graphics[at:at+len(encoded)]=encoded
            if kind==1:
                if code!=len(mapping):raise ValueError('Non-contiguous Gold object indices')
                mapping.append(base//128+code)
            checked_tiles+=1;checked_pixels+=width*width
        if mapping:(tables/f'f{index}.bin').write_bytes(struct.pack('<%dI'%len(mapping),*mapping))
    # Native plane 1 is the 8x8 prefix; plane 2 uses the entire 16x16
    # linear-nibble store. The original loader fixes its decoded size at 0x380000.
    raw=bytes(mwo3_codec.decompress(source(529)))
    if len(raw)!=0x380000:raise ValueError(f'Gold raw plane bytes: {len(raw):x}')
    bytes_=np.frombuffer(raw,np.uint8)
    pixels=np.stack([bytes_&15,bytes_>>4],axis=-1).reshape(-1)
    plane2=packed(pixels)
    plane1=packed(np.repeat(pixels[:0x4800*64].reshape(-1,8)[:,None,:],2,axis=1))
    graphics[0x3000000:0x3000000+len(plane1)]=plane1
    graphics[0x3400000:0x3400000+len(plane2)]=plane2
    # The original loader also exposes slot 1 to the sprite renderer. Reuse
    # the same decoded pixels, without a second graphics copy.
    plan2_codes=[0x3400000//128+i for i in range(len(plane2)//128)]
    (tables/'plan2.bin').write_bytes(struct.pack('<%dI'%len(plan2_codes),*plan2_codes))
    checked_pixels+=len(pixels)+0x4800*64
    (out/'graphics.bin').write_bytes(graphics)
    # e250 is a MAME-shaped 0x48000 image; remove only its 0x8000-byte
    # unmapped hole to match Machine's 0x8000 bank origin.
    sound=source(250)
    if len(sound)!=0x48000:raise ValueError('Gold sound image size')
    sound=sound[:0x8000]+sound[0x10000:]
    if [zlib.crc32(sound[:0x20000]),zlib.crc32(sound[0x20000:])] != [0x1BC323CF,0xBA6A5013]:
        raise ValueError('Gold sound program differs from the checked native sound entry seeds')
    (out/'sound_program.bin').write_bytes(sound)
    samples=source(251)
    if len(samples)!=0x400000:raise ValueError('Gold sample size')
    swapped=bytearray(samples);swapped[::2],swapped[1::2]=samples[1::2],samples[::2]
    if [zlib.crc32(swapped[:0x200000]),zlib.crc32(swapped[0x200000:])] != [0xAA47A601,0x2237BC53]:
        raise ValueError('Gold samples differ from original sound-program profile')
    (out/'samples.bin').write_bytes(samples)
    (tables/'carte.txt').write_text('# Gold uses fixed object banks from the original menu load record.\n')
    report=dict(game='alpha2gold',source_entries=provenance,original_menu_record=0x13A14,
        program_sha256=hashlib.sha256(program).hexdigest(),external_program_sections=0,
        extra_program_reservation='Unused FF-filled common asset bus; no borrowed program data',
        tiles_decoded=checked_tiles,pixels_roundtripped=checked_pixels,
        fixed_object_banks={'0':527,'1':529,'2':530,'3':531},plane_byte_bases=[0x3000000,0x3400000,0x3A00000],
        outputs={p.name:dict(bytes=p.stat().st_size,sha256=hashlib.sha256(p.read_bytes()).hexdigest())
                 for p in out.iterdir() if p.is_file()},
        playable=False,scope='Lossless source decoding; game-specific bank selection and original rendering still need live validation')
    (ROOT/'evidence/gold_board_assets.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2),flush=True)


if __name__=='__main__':main()
