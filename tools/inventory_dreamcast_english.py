#!/usr/bin/env python3
"""Preserve exact USA localization resources and Matching layout provenance."""
import hashlib,json,os,re,struct,sys
from pathlib import Path
from inspect_dreamcast_usa import ROOT,OriginalDonor,Iso9660
from dcdisc.image import open_image

def chunks(b):
 count=struct.unpack_from('<I',b)[0];assert 0<count<1000;at=2048;out={}
 for i in range(count):
  key,size=struct.unpack_from('<II',b,8+i*8);assert at+size<=len(b);out[key]=dict(key=key,offset=at,bytes=size,table_offset=8+i*8,data=b[at:at+size]);at+=(size+2047)//2048*2048
 return out

def main():
 os.environ['DCDISC_LIBCHDR']=str(ROOT/'build/tools/libalpha_chd.so')
 jp=open_image(str(ROOT.parent/'upload/dreamcast/extracted/Street Fighter Zero 3 Saikyo-ryu Dojo for Matching Service (Japan).chd'));us=OriginalDonor(ROOT.parent/'upload/dreamcast-usa/extracted/Street Fighter Alpha 3 (USA).chd');jiso=Iso9660(jp);uiso=Iso9660(us);jfiles={x.path:x for x in jiso.files()};ufiles={x.path:x for x in uiso.files()};cache=ROOT/'cache/dreamcast/english_donor';cache.mkdir(exist_ok=True)
 selected=sorted(p for p in ufiles if re.fullmatch(r'/(?:OP|WIN|END)[0-9A-F]{2}\.(?:PAC|BIN)',p))
 selected+=['/MSEL.PAC','/OPT.PAC','/WORLD.PAC','/WR_LOAD.PAC','/WR_SCR.PAC','/MEMORY.PAC','/ENTRY.PAC']
 records=[]
 for name in selected:
  if name not in jfiles or name not in ufiles:continue
  jb=jiso.read_path(name);ub=uiso.read_path(name);row=dict(name=name,japanese_lba=jfiles[name].lba,japanese_bytes=len(jb),usa_bytes=len(ub),japanese_sha256=hashlib.sha256(jb).hexdigest(),usa_sha256=hashlib.sha256(ub).hexdigest(),chunks=[])
  if name.endswith('.BIN'):
   (cache/name[1:]).write_bytes(ub);row['preserved_usa_code_data_for_offline_extraction']=True
  else:
   jc=chunks(jb);uc=chunks(ub)
   for key in sorted(jc.keys()|uc.keys()):
    j=jc.get(key);u=uc.get(key);r=dict(key=f'{key:08x}',japanese_bytes=j['bytes']if j else None,usa_bytes=u['bytes']if u else None,identical=bool(j and u and j['data']==u['data']))
    if j and u:r.update(japanese_offset=j['offset'],usa_offset=u['offset'],japanese_sha256=hashlib.sha256(j['data']).hexdigest(),usa_sha256=hashlib.sha256(u['data']).hexdigest())
    if not r['identical']:
     stem=name[1:].replace('.','_')+'_'+r['key'];
     if j:(cache/(stem+'_japanese.bin')).write_bytes(j['data'])
     if u:(cache/(stem+'_usa.bin')).write_bytes(u['data'])
     r['resource_stem']=stem
    row['chunks'].append(r)
  records.append(row)
 (ROOT/'reference/dreamcast_english_resources.json').write_text(json.dumps(dict(usa_media_sha256='1680185284880cd20a2d17d7294b62e15413965257f401bed82923106c671971',matching_boot_sha256='497b38ee883280be3dfc788fd2d4355ed583c1e9af84486a196bdf2b6dc4cca9',resource_records=records,original_media_unchanged=True,full_english_integration_verified=False),indent=2)+'\n')
 print('Paired resources',len(records),'retained bytes',sum(x.stat().st_size for x in cache.iterdir()))
 for prefix in ['OP','WIN','END','/']:
  subset=[r for r in records if r['name'].startswith('/'+prefix)if prefix!='/'];print(prefix,len(subset))
 jp.close();us.close()
if __name__=='__main__':main()
