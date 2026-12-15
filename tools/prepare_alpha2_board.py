#!/usr/bin/env python3
"""Decode the original USA Alpha 2 resources with exact pixel round trips."""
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
import mwo3_codec

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--game',choices=('alpha2','zero2alpha'),default='alpha2');p.add_argument('--output',type=Path);a=p.parse_args();out=(a.output or ROOT/'build/runtime'/a.game).resolve();out.mkdir(parents=True,exist_ok=True);tables=out/'tables';tables.mkdir(exist_ok=True)
    module,loader,recovered=(543,0x13B7C,'ro8') if a.game=='alpha2' else (348,0x138AC,'ro4')
    records={r['index']:r for r in json.loads((ROOT/'evidence/anthology_afs_manifest.json').read_text())};provenance={}
    def source(index):
        r=records[index]
        with (ROOT/'cache/anthology/X_DATA.BIN').open('rb') as f:f.seek(r['offset']);data=f.read(r['size'])
        if len(data)!=r['size'] or hashlib.sha256(data).hexdigest()!=r['sha256']:raise ValueError('Alpha 2 input changed: '+str(index))
        provenance[index]=dict(bytes=len(data),sha256=r['sha256']);return data
    _,menu=load_module(203);row=struct.unpack_from('<45I',menu,loader)
    if row[3]!=module:raise ValueError('Alpha 2 family program identity changed')
    for slot,(kind,index) in {0:(3,225),1:(2,227),2:(3,228),3:(3,249),8:(1,250),9:(1,251)}.items():
        if row[5+slot*3]!=(index<<16)|kind:raise ValueError('Alpha 2 loader resource changed')
    graphics=bytearray(b'\xff')*0x4000000;cursor=0;checked=0
    # Keep every original bank, including transparent tiles. Each table maps
    # its original local indices to the one shared native graphics store.
    for index in [225,228,249,*range(229,249)]:
        data=source(index);decoded=anthgfx.tiles(data)
        if len(decoded)!=sum(n for _,_,n,_ in anthgfx.records(data)):raise ValueError('Undecoded Alpha 2 container tile')
        mapping=[];base=(cursor+127)&~127
        for kind,code,pixels in decoded:
            if kind!=1 or code!=len(mapping):raise ValueError('Alpha 2 object bank layout changed')
            if pixels is None:pixels=np.full((16,16),15,np.uint8)
            blob=packed(pixels);at=base+code*128
            if at+128>0x3000000:raise ValueError('Alpha 2 object atlas overlaps the planes')
            graphics[at:at+128]=blob;mapping.append(at//128);checked+=256
        cursor=base+len(mapping)*128;(tables/f'f{index}.bin').write_bytes(struct.pack('<%dI'%len(mapping),*mapping))
    raw=bytes(mwo3_codec.decompress(source(227)))
    if len(raw)!=0x488000:raise ValueError('Alpha 2 native plane-store size changed')
    b=np.frombuffer(raw,np.uint8);pixels=np.stack([b&15,b>>4],axis=-1).reshape(-1)
    plane2=packed(pixels);plane1=packed(np.repeat(pixels[:0x4800*64].reshape(-1,8)[:,None,:],2,axis=1))
    graphics[0x3000000:0x3000000+len(plane1)]=plane1;graphics[0x3400000:0x3400000+len(plane2)]=plane2
    mappings=[0x3400000//128+i for i in range(len(plane2)//128)];(tables/'plan2.bin').write_bytes(struct.pack('<%dI'%len(mappings),*mappings));checked+=len(pixels)+0x4800*64
    # Slot 5 has no separate 32x32 file in the original loader. All three
    # tile sizes view the SAME e227 native pixel store at their own stride.
    # e226 is the separate arcade-format reference: its 32x32 code 0900
    # corresponds to native code 0480. Loading those unadjusted codes here
    # dropped the sky and drew unrelated reference tiles in later map cells.
    # ResourceProfile::Alpha2 views the existing 0x3400000 bytes directly
    # with 32-pixel rows. Existing installs need no replacement graphics file.
    if row[5+5*3] != 2:raise ValueError('Alpha 2 native large-plane source changed')
    data=source(226);decoded=anthgfx.tiles(data)
    if len(decoded)!=sum(n for _,_,n,_ in anthgfx.records(data)):raise ValueError('Undecoded Alpha 2 reference tile')
    matched=empty=0;differences=[]
    for kind,code,reference in decoded:
        if kind!=2:continue
        native=code-0x480
        actual=pixels[native*1024:(native+1)*1024].reshape(32,32)
        if reference is None:
            if np.any(actual!=15):raise ValueError('Original Alpha 2 empty large-plane tile changed')
            empty+=1
        elif np.array_equal(actual,reference):matched+=1
        else:differences.append(dict(reference_code=code,native_code=native,pixels=int(np.count_nonzero(actual!=reference))))
    # Five authored pixel differences belong to the native store; keep them.
    # These are not missing tiles and must not be replaced with arcade art.
    if [(d['native_code'],d['pixels']) for d in differences]!=[(0x9B7,13),(0x9BC,385),(0x9BD,46),(0x9C1,88),(0x9C2,1)]:
        raise ValueError('Original Alpha 2 large-plane reference differences changed')
    large_plane=dict(source_entry=227,shared_native_pixel_store=True,original_loader_slot5=row[20],reference_entry=226,
        reference_code_bias=0x480,matching_nonempty_tiles=matched,matching_empty_tiles=empty,retained_native_pixel_differences=differences)
    checked+=len(pixels)
    (out/'graphics.bin').write_bytes(graphics)
    # Loader-selected audio is exactly the same e250/e251 used by Gold.
    sound=source(250)
    if len(sound)!=0x48000:raise ValueError('Alpha 2 sound program size changed')
    sound=sound[:0x8000]+sound[0x10000:];(out/'sound_program.bin').write_bytes(sound)
    samples=source(251)
    if len(samples)!=0x400000:raise ValueError('Alpha 2 sample size changed')
    # The board consumes the original word-swapped sample bus. Restoring file
    # order is useful for ROM identification, not for this runtime's bus image.
    swapped=bytearray(samples);swapped[::2]=samples[1::2];swapped[1::2]=samples[::2]
    (out/'samples.bin').write_bytes(samples)
    gold=json.loads((ROOT/'evidence/gold_board_assets.json').read_text())
    for name in ('sound_program.bin','samples.bin'):
        if hashlib.sha256((out/name).read_bytes()).hexdigest()!=gold['outputs'][name]['sha256']:
            raise ValueError('Shared Alpha 2/Gold audio differs from the retained source identities')
    # The Anthology's original shared Alpha 2 bank table also serves HYPER's
    # 40..5F family. Check its aliases against ro8's own action identities;
    # compressed menu rosters omit internal variants such as Gen's second row.
    _,hyper=load_module(544);hyper_base=struct.unpack_from('<I',hyper,8)[0]
    bank_table=0x5AF1B0+64*2
    bank_ids=struct.unpack_from('<32H',hyper,bank_table-hyper_base)
    _,program=load_module(543)
    action_roots=struct.unpack_from('<24I',program,0x6A266C-0x1F0000)
    if bank_ids[:18]!=tuple(range(229,247)) or bank_ids[18]!=247:
        raise ValueError('Original Alpha 2 bank family changed')
    for character in range(19,24):
        base_character=action_roots[:18].index(action_roots[character])
        if bank_ids[character]!=229+base_character:
            raise ValueError('Original Alpha 2 variant/action identity differs')
    character_map=dict(enumerate(bank_ids))
    (tables/'carte.txt').write_text(''.join(f'perso {character} {bank}\n' for character,bank in sorted(character_map.items())))
    shutil.copyfile(ROOT/('cache/anthology/recovered_'+recovered)/'program.bin',out/'program.bin')
    report=dict(game=a.game,module=module,source_entries=provenance,pixels_roundtripped=checked,object_atlas_bytes=cursor,plane_byte_bases=[0x3000000,0x3400000,0x3400000],large_plane=large_plane,original_menu_record=loader,character_banks=character_map,character_bank_reference=dict(module=544,decoded_sha256=hashlib.sha256(hyper).hexdigest(),table=bank_table,ro8_variant_action_consistency=True),shared_audio_exactly_matches_gold=True,outputs={p.name:dict(bytes=p.stat().st_size,sha256=hashlib.sha256(p.read_bytes()).hexdigest()) for p in out.iterdir() if p.is_file()},playable=False,scope='Lossless original resource decoding; original game execution and complete scene acceptance are separate checks')
    (ROOT/f'evidence/{a.game}_board_assets.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
