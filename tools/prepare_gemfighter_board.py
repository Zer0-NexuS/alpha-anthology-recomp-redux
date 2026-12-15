#!/usr/bin/env python3
"""Decode the original three static Gem Fighter banks without dropping tiles."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import sys
import numpy as np
from prepare_gold_board import packed
from verified_module import load_module

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'third_party/hsfa/src/hsfa'))
import anthgfx


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--output',type=Path,default=ROOT/'build/runtime/gemfighter')
    out=ap.parse_args().output.resolve();out.mkdir(parents=True,exist_ok=True)
    tables=out/'tables';tables.mkdir(exist_ok=True)
    records={r['index']:r for r in json.loads((ROOT/'evidence/anthology_afs_manifest.json').read_text())}
    provenance={}
    def source(index):
        r=records[index]
        with (ROOT/'cache/anthology/X_DATA.BIN').open('rb') as f:f.seek(r['offset']);data=f.read(r['size'])
        if len(data)!=r['size'] or hashlib.sha256(data).hexdigest()!=r['sha256']:
            raise ValueError('Original Gem Fighter resource changed: '+str(index))
        provenance[index]=dict(bytes=len(data),sha256=r['sha256']);return data
    _,menu=load_module(203);row=struct.unpack_from('<45I',menu,0x13AC8)
    if row[3]!=536:raise ValueError('Gem Fighter program identity changed')
    for slot,(kind,index) in {0:(3,537),1:(3,538),2:(3,539),8:(1,540),9:(1,541)}.items():
        if row[5+slot*3]!=(index<<16)|kind:raise ValueError('Gem Fighter original resource slot changed')
    expected={537:[(1,0,65536)],538:[(0,0,13440),(1,17472,48064),(2,1680,2688)],539:[(1,0,32768)]}
    graphics=bytearray(b'\xff')*0x4000000;checked=0
    for index in (537,538,539):
        data=source(index)
        if [(k,c,n) for k,c,n,_ in anthgfx.records(data)]!=expected[index]:
            raise ValueError('Gem Fighter original tile layout changed')
        tiles=anthgfx.tiles(data)
        if len(tiles)!=sum(n for _,_,n in expected[index]):raise ValueError('Undecoded Gem Fighter tile')
        mapping=[0xFFFFFFFF]*(65536 if index!=539 else 32768)
        for kind,code,pixels in tiles:
            side=8<<kind
            if pixels is None:pixels=np.full((side,side),15,np.uint8)
            if pixels.shape!=(side,side):raise ValueError('Gem Fighter tile dimensions differ')
            if kind==0:
                blob=packed(np.repeat(pixels[:,None,:],2,axis=1));at=0x1000000+code*64
            elif kind==1:
                blob=packed(pixels)
                base={537:0,538:0x1800000,539:0x800000}[index];at=base+code*128
                mapping[code]=at//128
            elif kind==2:
                blob=packed(pixels);at=0x2000000+code*512
            else:raise ValueError('Unsupported original Gem Fighter tile kind')
            if at+len(blob)>len(graphics):raise ValueError('Gem Fighter tile store overflow')
            graphics[at:at+len(blob)]=blob;checked+=side*side
        (tables/f'f{index}.bin').write_bytes(struct.pack('<%dI'%len(mapping),*mapping))
    # The mixed e538 store supplies native planes and object slot 1.
    (tables/'carte.txt').write_text('# Original Gem Fighter: static object slots e537/e538/e539; no character bank swaps.\n',encoding='utf-8')
    (out/'graphics.bin').write_bytes(graphics)
    sound=source(540)
    if len(sound)!=0x48000:raise ValueError('Gem Fighter sound program size changed')
    sound=sound[:0x8000]+sound[0x10000:]
    (out/'sound_program.bin').write_bytes(sound)
    samples=source(541)
    if len(samples)!=0x800000:raise ValueError('Gem Fighter QSound bus size changed')
    (out/'samples.bin').write_bytes(samples)
    recovered=ROOT/'cache/anthology/recovered_ro7/program.bin'
    if recovered.exists():shutil.copyfile(recovered,out/'program.bin')
    report=dict(game='gemfighter',module=536,source_entries=provenance,original_menu_record=0x13AC8,
        object_slots=[537,538,539],dynamic_character_banks=False,
        plane_byte_bases=[0x1000000,0x1800000,0x2000000],pixels_roundtripped=checked,
        samples_preserve_original_word_swapped_bus=True,
        outputs={p.name:dict(bytes=p.stat().st_size,sha256=hashlib.sha256(p.read_bytes()).hexdigest())
                 for p in out.iterdir() if p.is_file()},playable=False,
        scope='Lossless original resource decoding; source service/music and scene acceptance remain separate')
    (ROOT/'evidence/gemfighter_board_assets.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
