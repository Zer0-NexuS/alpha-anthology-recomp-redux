"""Extract Alpha3's original fixed sprite-frame coordinates for its native menus."""
import hashlib,json,struct
from pathlib import Path
from verified_module import ROOT,load_module
from audit_anthology import mwo3_decode

def main():
    sha=lambda b:hashlib.sha256(b).hexdigest()
    _,resident=load_module(203)
    loader=struct.unpack_from('<40I',resident,0x137f8)
    assert loader[35]==289<<16|2 and loader[36]==0xa04000
    row=next(r for r in json.loads((ROOT/'evidence/anthology_afs_manifest.json').read_text())if r['index']==289)
    with (ROOT/'cache/anthology/X_DATA.BIN').open('rb')as stream:
        stream.seek(row['offset']);encoded=stream.read(row['size'])
    assert len(encoded)==239622 and sha(encoded)=='3769372dae33fba602910fef1cbaa1428b79a96e978e15ec68856c8fc1f04145'==row['sha256']
    data=mwo3_decode(encoded)
    assert len(data)==458036 and sha(data)=='848c87cce37e2b682f0eec2838ae3fc12c81c3659691e033fa4650d67dd10a61'
    native=(ROOT/'cache/anthology/recovered_ro3/ext_a04000.bin').read_bytes()
    assert data==bytes(v for n in range(0,len(native),2)for v in native[n:n+2][::-1])
    (ROOT/'cache/menu/native-options/alpha3-frames.bin').write_bytes(data)
    (ROOT/'src/native_options/original_alpha3_frame_identity181.h').write_text(
        '#pragma once\n#include "original_asset_identity.h"\nnamespace alpha::native_options {\n'
        f'inline constexpr AssetIdentity originalAlpha3FrameData{{"alpha3-frames.bin",{len(data)},"{sha(data)}"}};\n}}\n')
    proof={'module':253,'source_entry':289,'source_encoded_sha256':sha(encoded),'original_resident_loader_file_offset':'137F8',
           'loader_bank':10,'loader_kind':2,'original_load_address':'A04000','bytes':len(data),'sha256':sha(data),
           'native_word_swapped_extension_sha256':sha(native),'native_extension_byte_swap_exact':True,
           'scope':'Original fixed sprite-frame coordinates; immutable source data, not replacement placement rules',
           'generator_sha256':sha(Path(__file__).read_bytes())}
    (ROOT/'reference/original_alpha3_frame_data181.json').write_text(json.dumps(proof,indent=2)+'\n')
    print(json.dumps(proof,indent=2))
if __name__=='__main__':main()
