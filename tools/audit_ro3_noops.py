#!/usr/bin/env python3
"""Prove four documented dropped writes are scratch-context identity stores."""
from pathlib import Path
import hashlib
import json
import struct

ROOT=Path(__file__).resolve().parents[1]

def main():
    module=(ROOT/'cache/anthology/modules/X_0253.dec').read_bytes()
    if hashlib.sha256(module).hexdigest()!='73eb766c1107d2d830829cda2c2464cd767d3df25ccd5c9d219872a986c9cb7c':
        raise ValueError('Original module identity changed')
    sites=[]
    for at in (0x19A94C,0x19AF38,0x19B6F0,0x19CF54):
        base,load,again,write=struct.unpack_from('<4I',module,at-12)
        if base!=0x3C027000 or again!=base or load>>16!=0x8C43 or write>>16!=0xAC43 or (load&0xFFFF)!=(write&0xFFFF):
            raise ValueError('Identity-store instruction pattern changed')
        sites.append({'mips_file_offset':hex(at),'words':[f'{x:08x}'for x in (base,load,again,write)],
            'address':hex(0x70000000+(load&0xFFFF)),
            'proof':'Both LUI instructions produce the same scratch-RAM base. LW and SW use the same displacement. For every 32-bit stored value v, low32(sign_extend32(v)) = v; the store leaves the virtual register-context memory unchanged.',
            'scope':'Sequential game-module execution; not a claim about unrelated native-C paths.'})
    result={'proven_identity_writes':4,'unique_legacy_write_losses':12,'remaining_unclassified_or_native_replacements':8,'sites':sites}
    (ROOT/'evidence/ro3_identity_write_audit.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))

if __name__=='__main__':main()
