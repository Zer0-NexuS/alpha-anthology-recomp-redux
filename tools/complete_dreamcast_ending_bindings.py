#!/usr/bin/env python3
"""Resolve remaining ending imports from explicit original ABI call sites."""
import hashlib,json,struct
from pathlib import Path
from build_naomi_check import ROOT

def main():
 p=ROOT/'reference/dreamcast_ending_import_map.json';r=json.loads(p.read_text());j=(ROOT/'cache/dreamcast/zero3ms/1ST_READ.BIN').read_bytes();u=(ROOT/'cache/dreamcast/alpha3usa/1ST_READ.BIN').read_bytes();base=0x8c010000;read=lambda b,a:struct.unpack_from('<I',b,a-base)[0]
 assert hashlib.sha256(j).hexdigest()=='497b38ee883280be3dfc788fd2d4355ed583c1e9af84486a196bdf2b6dc4cca9'
 selected=json.loads((ROOT/'reference/dreamcast_usa_input.json').read_text());assert hashlib.sha256(u).hexdigest()==selected['selected']['/1ST_READ.BIN']['sha256']
 je=(ROOT/'cache/dreamcast/zero3ms/endings/END00.BIN').read_bytes();ue=(ROOT/'cache/dreamcast/english_donor/END00.BIN').read_bytes();word=lambda b,a:struct.unpack_from('<H',b,a)[0];long=lambda b,a:struct.unpack_from('<I',b,a)[0]
 pairs=[
  (read(u,0x8c0297a0),read(j,0x8c02e040),'Winner P1 profile pointer: original USA/Matching victory branches'),
  (read(u,0x8c0297a4),read(j,0x8c02e044),'Winner P2 profile pointer: original USA/Matching victory branches'),
  (long(ue,0x140),long(je,0x160),'Ending init PC94: same R3 literal load followed by MOV.B R0,@R3 atAA'),
  (long(ue,0x144),long(je,0x164),'Ending init PCA8: same R2 literal load followed by MOV.B R0,@R2 atAC'),
  (long(ue,0x148),long(je,0x168),'Ending init PCC2: same R4 save-flag object and member62'),
  (long(ue,0x14c),long(je,0x13c)+45,'Original state round counter: USA absolute state+2D, Matching explicit byte-offset2D'),
  (read(u,0x8c05f51c),read(j,0x8c065d5c),'Same text-object reset tail-call: USA5F502 /Matching65D42')]
 assert word(ue,0x94)&0xff00==word(je,0x94)&0xff00==0xd300
 assert word(ue,0xaa)==word(je,0xaa)==0x2300
 assert word(ue,0xa8)&0xff00==word(je,0xa8)&0xff00==0xd200
 assert word(ue,0xac)==word(je,0xac)==0x2200
 assert word(ue,0xc2)&0xff00==word(je,0xc2)&0xff00==0xd400
 assert long(ue,0x14c)==long(ue,0x11c)+45 and word(je,0xd2)==0xe02d and word(je,0xe2)==0xe02d
 assert u[0x5f502-0x10000:0x5f508-0x10000]==j[0x65d42-0x10000:0x65d48-0x10000]
 existing={int(x['usa'],16):int(x['matching'],16)for x in r['unique_bindings']};manual=[]
 for a,b,why in pairs:
  assert a not in existing or existing[a]==b;existing[a]=b;manual.append(dict(usa=hex(a),matching=hex(b),source=why))
 assert not r['ambiguous'];assert {int(x['usa'],16)for x in r['unmapped']}<={x[0]for x in pairs}
 r.update(explicit_bindings=manual,resolved_map={hex(a):hex(b)for a,b in sorted(existing.items())},all_outside_imports_resolved=True,matching_extra_unlock=dict(usa_return_pc='0x8c8000de',matching_source_pcs=['0x8c8000e2','0x8c8000fa'],state='0x8c1f3158',context='0x8c1f3228',save_flags='0x8c0d33cc',preserve_extra_bit=1))
 p.write_text(json.dumps(r,indent=2)+'\n');print('Source-resolved ending imports',len(existing),'explicit ABI bindings',len(manual))
if __name__=='__main__':main()
