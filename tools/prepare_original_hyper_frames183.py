"""Recover Hyper's own immutable fixed sprite coordinates from the disc loader."""
import hashlib,json,struct
from pathlib import Path
from verified_module import ROOT,load_module
from audit_anthology import mwo3_decode
def main():
 sha=lambda b:hashlib.sha256(b).hexdigest()
 _,resident=load_module(203)
 assert struct.unpack_from('<2I',resident,0x13cbc)==(547<<16|2,0xc84000)
 row=next(r for r in json.loads((ROOT/'evidence/anthology_afs_manifest.json').read_text())if r['index']==547)
 with (ROOT/'cache/anthology/X_DATA.BIN').open('rb')as f:f.seek(row['offset']);encoded=f.read(row['size'])
 assert len(encoded)==299056 and sha(encoded)==row['sha256']=='76d187d47c0653d9a21ae3059a07ee84bb066b5a4ab1161998c2f11252cfff34'
 data=mwo3_decode(encoded);native=(ROOT/'cache/anthology/recovered_ro9/ext_c84000.bin').read_bytes()
 assert len(data)==553352 and sha(data)=='f16fca27e65ab927777807e754fef1abda25294387e90397ce65fea8022ce364'
 assert sha(native)=='214b29fb3045d0a7ea2561127724d595f63e5f4f168f68bc39f86cc49d4decca'
 assert data==bytes(v for n in range(0,len(native),2)for v in native[n:n+2][::-1])
 destination=ROOT/'cache/menu/native-options';destination.mkdir(parents=True,exist_ok=True)
 (destination/'hyper-frames.bin').write_bytes(data)
 _,module=load_module(544);(destination/'hyper.module').write_bytes(module)
 (ROOT/'src/native_options/original_hyper_frame_identity183.h').write_text('#pragma once\n#include "original_asset_identity.h"\nnamespace alpha::native_options {\n'+f'inline constexpr AssetIdentity originalHyperModule{{"hyper.module",{len(module)},"{sha(module)}"}};\n'+f'inline constexpr AssetIdentity originalHyperFrameData{{"hyper-frames.bin",{len(data)},"{sha(data)}"}};\n}}\n')
 report={'source_entry':547,'encoded_sha256':sha(encoded),'resident_loader_file_offset':'13CBC','original_load_address':'C84000','bytes':len(data),'sha256':sha(data),'native_word_swap_exact':True,'native_sha256':sha(native),'generator_sha256':sha(Path(__file__).read_bytes()),'scope':'Hyper own immutable sprite coordinates only; no Upper or Alpha3 asset substitution'}
 (ROOT/'reference/original_hyper_frame_data183.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
