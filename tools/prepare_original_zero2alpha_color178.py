"""Prepare Zero2Alpha's own native Color Edit masks and pinned original module."""
from pathlib import Path
import hashlib,json,struct,sys
import numpy as np
from verified_module import load_module,ROOT
sys.path.insert(0,str(ROOT/'third_party/hsfa/src/hsfa'))
import anthgfx
from lz148778 import decompress

def digest(data):return hashlib.sha256(data).hexdigest()
def main():
    pinned=json.loads((ROOT/'reference/original_zero2alpha_color_vectors178.json').read_text())
    blob=(ROOT/'cache/tests/zero2alpha_color_preview_vectors178.bin').read_bytes()
    assert digest(blob)==pinned['original_records_sha256'] and blob[:8]==b'Z2NCLR01'
    _,module=load_module(348);assert digest(module)==pinned['module_sha256']
    _,resident=load_module(203);loader=struct.unpack_from('<45I',resident,0x138ac)
    banks={0:225,2:228,3:249}
    for bank,index in banks.items():assert loader[5+bank*3]==index<<16|3
    rows=[];at=8
    while at<len(blob):
        character,sample,field,size=struct.unpack_from('<BBHI',blob,at);at+=8
        actor=blob[at:at+64];at+=64;palette=blob[at:at+96];at+=96;objects=blob[at:at+size];at+=size
        assert character<29 and sample<6 and field<32 and 36<size<=8192 and objects[-4:]==b'\0\x80\0\x80'
        rows.append((character,sample,field,actor,palette,objects))
    assert at==len(blob) and len(rows)==5568
    assert all(len({r[-1]for r in rows if r[0]==c})==1 for c in range(29))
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
    directory=ROOT/'cache/menu/native-options';(directory/'color-preview-zero2alpha').mkdir(exist_ok=True)
    (directory/'zero2alpha.module').write_bytes(module)
    outputs=[];locations=[]
    for page,start in enumerate(range(0,len(selected),256)):
        group=selected[start:start+256];width=512;height=((len(group)+31)//32)*240
        rgba=np.full((height,width,4),255,dtype=np.uint8);rgba[...,3]=0
        for slot,key in enumerate(group):
            x=slot%32*16;y=slot//32*240;tile=pixels[key]
            for pen in range(15):rgba[y+pen*16:y+(pen+1)*16,x:x+16,3]=np.where(tile==pen,255,0)
            locations.append({'bank':key[0],'code':key[1],'page':page,'x':x,'y':y,'pixel_indices_sha256':digest(tile.tobytes())})
        payload=b'AAMENU1\0'+struct.pack('<II',width,height)+rgba.tobytes();name=f'color-preview-zero2alpha/masks-{page:03}.rgba';(directory/name).write_bytes(payload)
        outputs.append({'name':name,'bytes':len(payload),'sha256':digest(payload),'width':width,'height':height})
    header=['#pragma once','#include "original_color_identity164.h"','namespace alpha::native_options {',
            f'inline constexpr AssetIdentity originalZero2AlphaModule{{"zero2alpha.module",{len(module)},"{digest(module)}"}};',
            f'inline constexpr std::array<AssetIdentity,{len(outputs)}> originalZero2AlphaColorAssets{{{{']
    header+=['{"'+r['name']+'",'+str(r['bytes'])+',"'+r['sha256']+'"},'for r in outputs]
    header+=['}};',f'inline constexpr std::array<ColorTileLocation,{len(locations)}> originalZero2AlphaColorTiles{{{{']
    header+=['{'+str((r['bank']<<16)|r['code'])+','+str(r['page'])+','+str(r['x'])+','+str(r['y'])+'},'for r in locations]
    header+=['}};','}'];(ROOT/'src/native_options/original_zero2alpha_color_identity178.h').write_text('\n'.join(header)+'\n')
    proof={**pinned,'source_banks':provenance,'tiles':locations,'outputs':outputs,'runtime_pixel_decoding':False,'runtime_palette_tint':'GPU','generator_sha256':digest(Path(__file__).read_bytes())}
    (directory/'color-preview-zero2alpha/manifest.json').write_text(json.dumps(proof,indent=2)+'\n')
    (ROOT/'reference/original_zero2alpha_color178.json').write_text(json.dumps({k:v for k,v in proof.items()if k!='tiles'},indent=2)+'\n')
    print(json.dumps({'tiles':len(locations),'pages':len(outputs),'bytes':sum(r['bytes']for r in outputs),'banks':banks},indent=2))

if __name__=='__main__':main()
