#!/usr/bin/env python3
"""Preserve source-verified original Matching ending modules for native compilation."""
import hashlib,json,os,sys
from pathlib import Path
from build_naomi_check import ROOT
sys.path.insert(0,str(ROOT/'third_party/dream-recomp/tools/dcdisc'))
from dcdisc.image import open_image
from dcdisc.iso9660 import Iso9660

def main():
 os.environ['DCDISC_LIBCHDR']=str(ROOT/'build/tools/libalpha_chd.so');disc=open_image(str(ROOT.parent/'upload/dreamcast/extracted/Street Fighter Zero 3 Saikyo-ryu Dojo for Matching Service (Japan).chd'));iso=Iso9660(disc);files={x.path:x for x in iso.files()};r=json.loads((ROOT/'reference/dreamcast_english_resources.json').read_text());out=ROOT/'cache/dreamcast/zero3ms/endings';out.mkdir(exist_ok=True);rows=[]
 for f in r['resource_records']:
  if not f['name'].startswith('/END')or not f['name'].endswith('.BIN'):continue
  data=iso.read_path(f['name']);assert len(data)==f['japanese_bytes']and hashlib.sha256(data).hexdigest()==f['japanese_sha256'];p=out/f['name'][1:];p.write_bytes(data);rows.append(dict(name=p.stem,lba=files[f['name']].lba,base='0x8c800000',bytes=len(data),original_sha256=f['japanese_sha256'],usa_sha256=f['usa_sha256']))
 assert len(rows)==33;(out/'originals.json').write_text(json.dumps(dict(original_media_unchanged=True,modules=rows),indent=2)+'\n');disc.close();print('Preserved original native ending modules',len(rows),'bytes',sum(r['bytes']for r in rows))
if __name__=='__main__':main()
