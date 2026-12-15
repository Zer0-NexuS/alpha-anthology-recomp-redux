"""Prepare Alpha3's own native Color Edit masks and pinned original module."""
from pathlib import Path
import hashlib,json,struct,sys
import numpy as np
from verified_module import load_module,ROOT
sys.path.insert(0,str(ROOT/'third_party/hsfa/src/hsfa'))
import anthgfx
from lz148778 import decompress
from prepare_gold_board import packed

def digest(data):return hashlib.sha256(data).hexdigest()
def main():
    pinned=json.loads((ROOT/'reference/original_alpha3_color_vectors181.json').read_text())
    blob=(ROOT/'cache/tests/alpha3_color_preview_vectors181.bin').read_bytes()
    assert digest(blob)==pinned['original_records_sha256'] and blob[:8]==b'A3NCLR01'
    _,module=load_module(253);assert digest(module)==pinned['module_sha256']
    _,resident=load_module(203);loader=struct.unpack_from('<45I',resident,0x137f8)
    banks={0:254}
    for bank,index in banks.items():assert loader[5+bank*3]==index<<16|3
    rows=[];at=8
    while at<len(blob):
        character,sample,field,size=struct.unpack_from('<BBHI',blob,at);at+=8
        actor=blob[at:at+64];at+=64;palette=blob[at:at+96];at+=96;objects=blob[at:at+size];at+=size
        assert character in pinned['selectable_character_ids'] and sample<pinned['sample_counts'][str(character)] and field<32 and 36<size<=8192 and objects[-4:]==b'\0\x80\0\x80'
        rows.append((character,sample,field,actor,palette,objects))
    assert at==len(blob) and len(rows)==5376
    assert all(len({r[-1]for r in rows if r[0]==c})==1 for c in pinned['selectable_character_ids'])
    selected=set()
    for row in rows:
        for at in range(32,len(row[-1])-4,8):
            x,y,code,attr=struct.unpack_from('<4H',row[-1],at);bank=y>>13&7
            assert bank in banks and attr&31<3 and x>>13==7
            nx=(attr>>8&15)+1;ny=(attr>>12&15)+1
            for cy in range(ny):
                for cx in range(nx):
                    fx=nx-1-cx if attr&32 else cx;fy=ny-1-cy if attr&64 else cy
                    local=code+fx+16*fy if attr&96 else(code&~15)+((code+fx)&15)+16*fy
                    selected.add((bank,local))
    selected=sorted(selected);manifest={r['index']:r for r in json.loads((ROOT/'evidence/anthology_afs_manifest.json').read_text())}
    pixels={};provenance={}
    for bank,index in banks.items():
        entry=manifest[index]
        with (ROOT/'cache/anthology/X_DATA.BIN').open('rb')as stream:stream.seek(entry['offset']);source=stream.read(entry['size'])
        assert digest(source)==entry['sha256'];provenance[bank]={'entry':index,'sha256':entry['sha256']}
        _,first,count,at=next(r for r in anthgfx.records(source)if r[0]==1)
        for chosen,code in selected:
            if chosen!=bank:continue
            assert first<=code<first+count
            value=struct.unpack_from('<I',source,at+(code-first)*4)[0]
            if not value:tile=np.full((16,16),15,dtype=np.uint8)
            else:
                offset=value&0x7fffffff;raw=decompress(source,offset,128)if value&0x80000000 else source[offset:offset+128]
                assert len(raw)==128;tile=anthgfx.pixels(raw,16)
            pixels[bank,code]=tile
    directory=ROOT/'cache/menu/native-options';(directory/'color-preview-alpha3').mkdir(exist_ok=True)
    (directory/'alpha3.module').write_bytes(module)
    outputs=[];locations=[]
    for page,start in enumerate(range(0,len(selected),256)):
        group=selected[start:start+256];width=512;height=((len(group)+31)//32)*240
        rgba=np.full((height,width,4),255,dtype=np.uint8);rgba[...,3]=0
        for slot,key in enumerate(group):
            x=slot%32*16;y=slot//32*240;tile=pixels[key]
            for pen in range(15):rgba[y+pen*16:y+(pen+1)*16,x:x+16,3]=np.where(tile==pen,255,0)
            locations.append({'bank':key[0],'code':key[1],'page':page,'x':x,'y':y,'pixel_indices_sha256':digest(tile.tobytes())})
        payload=b'AAMENU1\0'+struct.pack('<II',width,height)+rgba.tobytes();name=f'color-preview-alpha3/masks-{page:03}.rgba';(directory/name).write_bytes(payload)
        outputs.append({'name':name,'bytes':len(payload),'sha256':digest(payload),'width':width,'height':height})
    header=['#pragma once','#include "original_color_identity164.h"','namespace alpha::native_options {',
            f'inline constexpr AssetIdentity originalAlpha3Module{{"alpha3.module",{len(module)},"{digest(module)}"}};',
            f'inline constexpr std::array<AssetIdentity,{len(outputs)}> originalAlpha3ColorAssets{{{{']
    header+=['{"'+r['name']+'",'+str(r['bytes'])+',"'+r['sha256']+'"},'for r in outputs]
    header+=['}};',f'inline constexpr std::array<ColorTileLocation,{len(locations)}> originalAlpha3ColorTiles{{{{']
    header+=['{'+str((r['bank']<<16)|r['code'])+','+str(r['page'])+','+str(r['x'])+','+str(r['y'])+'},'for r in locations]
    header+=['}};','}'];(ROOT/'src/native_options/original_alpha3_color_identity181.h').write_text('\n'.join(header)+'\n')
    # Isolated source-derived bank0 atlas for the independent board-raster
    # oracle. It is a private preview fixture, not full runtime game graphics.
    count=max(code for bank,code in selected)+1
    graphics=bytearray(b'\xff')*(count*128)
    for (bank,code),tile in pixels.items():graphics[code*128:(code+1)*128]=packed(tile)
    reference_graphics=ROOT/'cache/tests/alpha3_color_graphics181.bin';reference_graphics.write_bytes(graphics)
    mapping=struct.pack('<%dI'%count,*range(count));(ROOT/'cache/tests/alpha3_color_bank0_table181.bin').write_bytes(mapping)
    proof={**pinned,'source_banks':provenance,'tiles':locations,'outputs':outputs,'runtime_pixel_decoding':False,'runtime_palette_tint':'GPU','generator_sha256':digest(Path(__file__).read_bytes()),'private_board_reference_graphics':{'path':str(reference_graphics.relative_to(ROOT)),'bytes':len(graphics),'sha256':digest(graphics),'bank0_table_sha256':digest(mapping),'full_runtime_game_graphics':False}}
    (directory/'color-preview-alpha3/manifest.json').write_text(json.dumps(proof,indent=2)+'\n')
    (ROOT/'reference/original_alpha3_color181.json').write_text(json.dumps({k:v for k,v in proof.items()if k!='tiles'},indent=2)+'\n')
    print(json.dumps({'tiles':len(locations),'pages':len(outputs),'bytes':sum(r['bytes']for r in outputs),'banks':banks},indent=2))

if __name__=='__main__':main()
