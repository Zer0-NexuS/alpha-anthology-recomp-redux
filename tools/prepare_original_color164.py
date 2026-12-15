"""Prepare original Color Edit sprite masks for direct native GPU composition.

Decode original tile assets offline. Runtime only uploads the verified white/
alpha masks and applies the original palette through GPU texture tinting.
"""
from pathlib import Path
import hashlib,json,struct,sys
import numpy as np
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'third_party/hsfa/src/hsfa'))
import anthgfx
from lz148778 import decompress
SHA='a6d607c2f0cc5c18edd688e32ad8e3e21470f68f63d87a0821ee4843eced39d8'
BANKS={0:527,2:530,3:531}
def digest(data):return hashlib.sha256(data).hexdigest()
def records(blob):
    assert blob[:8]==b'GLDCLR01';at=8
    while at<len(blob):
        character,sample,field,size=struct.unpack_from('<BBHI',blob,at);at+=8
        actor=blob[at:at+64];at+=64;palette=blob[at:at+96];at+=96;objects=blob[at:at+size];at+=size
        assert character<30 and sample<6 and field<32 and 36<size<=8192 and objects[-4:]==b'\0\x80\0\x80'
        yield character,sample,field,actor,palette,objects
    assert at==len(blob)
def keys(objects):
    for at in range(32,len(objects)-4,8):
        x,y,code,attr=struct.unpack_from('<4H',objects,at);bank=y>>13&7
        assert bank in BANKS and (attr&31)<3 and x>>13==7
        nx=(attr>>8&15)+1;ny=(attr>>12&15)+1
        for row in range(ny):
            for col in range(nx):
                cx=nx-1-col if attr&32 else col;cy=ny-1-row if attr&64 else row
                local=code+cx+16*cy if attr&96 else(code&~15)+((code+cx)&15)+16*cy
                yield bank,local
def main():
    blob=(ROOT/'cache/tests/gold_color_preview_vectors164.bin').read_bytes();assert digest(blob)==SHA
    rows=list(records(blob));assert len(rows)==5760
    assert all(len({row[-1] for row in rows if row[0]==character})==1 for character in range(30))
    selected=sorted({key for row in rows for key in keys(row[-1])})
    assert len(selected)==536
    source_records={r['index']:r for r in json.loads((ROOT/'evidence/anthology_afs_manifest.json').read_text())}
    sources={};provenance={};pixels={}
    for bank,index in BANKS.items():
        entry=source_records[index]
        with (ROOT/'cache/anthology/X_DATA.BIN').open('rb') as stream:stream.seek(entry['offset']);source=stream.read(entry['size'])
        assert digest(source)==entry['sha256'];provenance[bank]={'entry':index,'sha256':entry['sha256']}
        table=next(r for r in anthgfx.records(source) if r[0]==1);_,first,count,at=table
        for chosen,code in selected:
            if chosen!=bank:continue
            assert first<=code<first+count;value=struct.unpack_from('<I',source,at+(code-first)*4)[0]
            if not value:tile=np.full((16,16),15,dtype=np.uint8)
            else:
                offset=value&0x7fffffff;raw=decompress(source,offset,128) if value&0x80000000 else source[offset:offset+128]
                assert len(raw)==128;tile=anthgfx.pixels(raw,16)
            pixels[bank,code]=tile
    directory=ROOT/'cache/menu/native-options/color-preview';directory.mkdir(exist_ok=True)
    outputs=[];locations=[]
    for page,start in enumerate(range(0,len(selected),256)):
        group=selected[start:start+256];width=512;height=((len(group)+31)//32)*240
        rgba=np.full((height,width,4),255,dtype=np.uint8);rgba[...,3]=0
        for slot,key in enumerate(group):
            x=slot%32*16;y=slot//32*240;tile=pixels[key]
            for pen in range(15):rgba[y+pen*16:y+(pen+1)*16,x:x+16,3]=np.where(tile==pen,255,0)
            locations.append({'bank':key[0],'code':key[1],'page':page,'x':x,'y':y,'pixel_indices_sha256':digest(tile.tobytes())})
        payload=b'AAMENU1\0'+struct.pack('<II',width,height)+rgba.tobytes();name=f'masks-{page:03}.rgba';(directory/name).write_bytes(payload)
        outputs.append({'name':'color-preview/'+name,'bytes':len(payload),'sha256':digest(payload),'width':width,'height':height})
    header=['#pragma once','#include "original_asset_identity.h"','#include <array>','namespace alpha::native_options {',
            'struct ColorTileLocation {uint32_t key;unsigned page,x,y;};',f'inline constexpr std::array<AssetIdentity,{len(outputs)}> originalColorAssets{{{{']
    header += ['{"'+r['name']+'",'+str(r['bytes'])+',"'+r['sha256']+'"},' for r in outputs]
    header += ['}};',f'inline constexpr std::array<ColorTileLocation,{len(locations)}> originalColorTiles{{{{']
    header += ['{'+str((r['bank']<<16)|r['code'])+','+str(r['page'])+','+str(r['x'])+','+str(r['y'])+'},' for r in locations]
    header += ['}};','}'];(ROOT/'src/native_options/original_color_identity164.h').write_text('\n'.join(header)+'\n')
    result={'original_records_sha256':SHA,'records':len(rows),'characters':30,'samples':6,'original_poses_are_static':True,
            'source_banks':provenance,'tiles':locations,'outputs':outputs,'generator_sha256':digest(Path(__file__).read_bytes()),
            'runtime_pixel_decoding':False,'runtime_palette_tint':'GPU','mask_transparency_index':15}
    (directory/'manifest.json').write_text(json.dumps(result,indent=2)+'\n');(ROOT/'reference/original_color164.json').write_text(json.dumps({k:v for k,v in result.items() if k!='tiles'},indent=2)+'\n')
    print(json.dumps({'tiles':len(locations),'pages':len(outputs),'bytes':sum(r['bytes'] for r in outputs),'outputs':outputs},indent=2))
if __name__=='__main__':main()
