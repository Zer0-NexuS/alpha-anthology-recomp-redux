#!/usr/bin/env python3
"""Preserve original padded allocations for larger English menu subresources."""
import hashlib,json,os,struct,sys
from pathlib import Path
from build_naomi_check import ROOT
sys.path.insert(0,str(ROOT/'third_party/dream-recomp/tools/dcdisc'))
from dcdisc.image import open_image
from dcdisc.iso9660 import Iso9660

def main():
 os.environ['DCDISC_LIBCHDR']=str(ROOT/'build/tools/libalpha_chd.so');disc=open_image(str(ROOT.parent/'upload/dreamcast/extracted/Street Fighter Zero 3 Saikyo-ryu Dojo for Matching Service (Japan).chd'));iso=Iso9660(disc)
 records=json.loads((ROOT/'reference/dreamcast_english_resources.json').read_text())['resource_records'];out=ROOT/'cache/dreamcast/english_donor';rows=[]
 for f in records:
  if f['name']not in ['/WR_LOAD.PAC']:continue
  data=iso.read_path(f['name']);assert hashlib.sha256(data).hexdigest()==f['japanese_sha256'];count=struct.unpack_from('<I',data)[0]
  for r in f['chunks']:
   if r['identical']or not r.get('usa_bytes')or r['usa_bytes']<=r['japanese_bytes']:continue
   key=int(r['key'],16);index=next(i for i in range(count)if struct.unpack_from('<I',data,8+8*i)[0]==key);slot_size=(r['japanese_bytes']+2047)//2048*2048;assert r['usa_bytes']<=slot_size
   name=r['resource_stem']+'_japanese_slot.bin';blob=data[r['japanese_offset']:r['japanese_offset']+slot_size];assert len(blob)==slot_size;(out/name).write_bytes(blob)
   rows.append(dict(name=f['name'],key=r['key'],lba=f['japanese_lba'],slot_offset=r['japanese_offset'],slot_bytes=slot_size,slot_source=name,slot_sha256=hashlib.sha256(blob).hexdigest(),header_size_offset=12+8*index,original_bytes=r['japanese_bytes'],english_bytes=r['usa_bytes'],donor_source=r['resource_stem']+'_usa.bin',donor_sha256=r['usa_sha256'],header_before=list(data[12+8*index:16+8*index])))
 assert len(rows)==1
 (ROOT/'reference/dreamcast_menu_slot_adapters.json').write_text(json.dumps(dict(original_media_unchanged=True,aligned_allocations_unchanged=True,resources=rows),indent=2)+'\n');disc.close();print('Preserved',len(rows),'original padded menu slot')
if __name__=='__main__':main()
