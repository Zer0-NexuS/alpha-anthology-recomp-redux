#!/usr/bin/env python3
"""Decode Alpha's original flat CPS-2 graphics and sound, with pixel round trips."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys
import zlib
import numpy as np
from verified_module import load_module
from prepare_gold_board import packed

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'third_party/hsfa/src/hsfa'))
import mwo3_codec


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path,default=ROOT/'build/runtime/alpha')
    out=parser.parse_args().output.resolve();out.mkdir(parents=True,exist_ok=True)
    tables=out/'tables';tables.mkdir(exist_ok=True)
    records={r['index']:r for r in json.loads((ROOT/'evidence/anthology_afs_manifest.json').read_text())}
    provenance={}

    def source(index):
        r=records[index]
        with (ROOT/'cache/anthology/X_DATA.BIN').open('rb') as f:
            f.seek(r['offset']);data=f.read(r['size'])
        if len(data)!=r['size'] or hashlib.sha256(data).hexdigest()!=r['sha256']:
            raise ValueError(f'Original Alpha entry {index} changed')
        provenance[index]=dict(bytes=len(data),sha256=r['sha256'])
        return data

    _,menu=load_module(203)
    row=struct.unpack_from('<45I',menu,0x13690)
    for slot,(kind,index) in {1:(2,207),8:(1,221),9:(1,222)}.items():
        if row[5+slot*3]!=(index<<16)|kind:
            raise ValueError('Original Alpha load record changed')
    raw=bytes(mwo3_codec.decompress(source(207)))
    if len(raw)!=0x7F0000 or hashlib.sha256(raw).hexdigest()!='06f7acde50766cfcea235296600dc959aec17c20edfceb6624f58f30d3c3ddf9':
        raise ValueError('Original Alpha flat graphics changed')
    p=np.frombuffer(raw,np.uint8)
    pixels=np.stack([p&15,p>>4],axis=-1).reshape(-1)
    flat=packed(pixels)
    # All source 16x16 and 32x32 art shares this exact tile store. Eight-pixel
    # tiles need duplicate halves for the board's 16-pixel strip fetch format.
    small=pixels[:0x10000*64].reshape(-1,8)
    small=packed(np.repeat(small[:,None,:],2,axis=1))
    graphics=bytearray(b'\xff')*0x4000000
    graphics[0x800000:0x800000+len(flat)]=flat
    graphics[0x1000000:0x1000000+len(small)]=small
    (out/'graphics.bin').write_bytes(graphics)
    mapping=list(range(0x800000//128,0x800000//128+0x10000))
    (tables/'f207.bin').write_bytes(struct.pack('<%dI'%len(mapping),*mapping))
    (tables/'carte.txt').write_text('# Alpha uses the original flat e207 tile store.\n',encoding='utf-8')
    sound=source(221)
    if len(sound)!=0x48000:
        raise ValueError('Original Alpha sound image size changed')
    # This is the original MAME-shaped ROM gap, not a removed code section.
    sound=sound[:0x8000]+sound[0x10000:]
    (out/'sound_program.bin').write_bytes(sound)
    samples=source(222)
    if len(samples)!=0x400000:
        raise ValueError('Original Alpha samples size changed')
    swapped=bytearray(samples);swapped[::2]=samples[1::2];swapped[1::2]=samples[::2]
    (out/'samples.bin').write_bytes(swapped)
    recovered=ROOT/'cache/anthology/recovered_ro1/program.bin'
    if recovered.exists():
        (out/'program.bin').write_bytes(recovered.read_bytes())
    report=dict(game='alpha',source_entries=provenance,original_menu_record=0x13690,
        raw_graphics_bytes=len(raw),flat_tiles=len(raw)//128,
        pixels_roundtripped=len(pixels)+0x10000*64,
        object_byte_base=0x800000,plane_byte_bases=[0x1000000,0x800000,0x800000],
        sound_crc32=f'{zlib.crc32(sound):08x}',samples_crc32=f'{zlib.crc32(swapped):08x}',
        outputs={p.name:dict(bytes=p.stat().st_size,sha256=hashlib.sha256(p.read_bytes()).hexdigest())
                 for p in out.iterdir() if p.is_file()},playable=False,
        scope='Original flat graphics/sound decoding only; source services, alternate filters and gameplay remain to validate')
    (ROOT/'evidence/alpha_board_assets.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
