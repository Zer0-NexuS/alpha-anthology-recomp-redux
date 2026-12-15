"""Extract Upper's own fixed sprite-frame bank from its original resident loader."""
import hashlib,json,struct
from pathlib import Path
from verified_module import ROOT,load_module
from audit_anthology import mwo3_decode

def main():
 sha=lambda b:hashlib.sha256(b).hexdigest()
 _,resident=load_module(203)
 assert struct.unpack_from('<2I',resident,0x139ec)==(390<<16|2,0xb04000)
 row=next(r for r in json.loads((ROOT/'evidence/anthology_afs_manifest.json').read_text())if r['index']==390)
 with (ROOT/'cache/anthology/X_DATA.BIN').open('rb')as f:f.seek(row['offset']);encoded=f.read(row['size'])
 assert len(encoded)==264512 and sha(encoded)=='58c5541a8a324eb18c0ed28e08abfab7f33f86d9d5559aae1c3fa5d5ef6a0970'==row['sha256']
 data=mwo3_decode(encoded);native=(ROOT/'cache/anthology/recovered_ro5/ext_b04000.bin').read_bytes()
 assert len(data)==499532 and sha(data)=='3c603c777aad16de2fc8a65c5c7382864c1650d21d8891c8126cb8d789e2ce74'
 assert data==bytes(v for n in range(0,len(native),2)for v in native[n:n+2][::-1])
 (ROOT/'cache/menu/native-options/upper-frames.bin').write_bytes(data)
 _,module=load_module(350);(ROOT/'cache/menu/native-options/upper.module').write_bytes(module)
 (ROOT/'src/native_options/original_upper_frame_identity182.h').write_text('#pragma once\n#include "original_asset_identity.h"\nnamespace alpha::native_options {\n'+f'inline constexpr AssetIdentity originalUpperFrameData{{"upper-frames.bin",{len(data)},"{sha(data)}"}};\n}}\n')
 proof={'module':350,'source_entry':390,'source_encoded_sha256':sha(encoded),'resident_loader_file_offset':'139EC','original_load_address':'B04000','bytes':len(data),'sha256':sha(data),'native_word_swapped_extension_sha256':sha(native),'native_extension_byte_swap_exact':True,'scope':'Original Upper fixed sprite coordinates; no Alpha3 asset substitution','generator_sha256':sha(Path(__file__).read_bytes())}
 (ROOT/'reference/original_upper_frame_data182.json').write_text(json.dumps(proof,indent=2)+'\n');print(json.dumps(proof,indent=2))
if __name__=='__main__':main()
