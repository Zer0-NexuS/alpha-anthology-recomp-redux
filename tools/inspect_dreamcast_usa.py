#!/usr/bin/env python3
"""Read the original CHDv4 English donor privately, without rewriting media."""
import hashlib,json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'third_party/dream-recomp/tools/dcdisc'))
from dcdisc.image import DiscImage,Track
from dcdisc.iso9660 import Iso9660
from saturn_disc import RawChd,parse_track
class OriginalDonor(DiscImage):
 def __init__(self,path):
  self.raw=RawChd(path);self.path=str(path);self.tracks=[];self.offsets={};lba=physical=0
  for text in self.raw.metadata:
   r=parse_track(text);assert r['pregap']==r['postgap']==0
   assert r['type']in ('MODE1_RAW','AUDIO');t=Track(r['track'],lba,r['frames'],2352,r['type']!='AUDIO');self.tracks.append(t);self.offsets[t.number]=physical;lba+=r['frames'];physical+=(r['frames']+3)//4*4
  assert self.hd_track.lba==45000
 def read_raw_sector(self,lba):
  t=self.track_for_lba(lba);return self.raw.raw((self.offsets[t.number]+lba-t.lba)*2448,2352)
 def close(self):self.raw.close()
def main():
 path=ROOT.parent/'upload/dreamcast-usa/extracted/Street Fighter Alpha 3 (USA).chd';disc=OriginalDonor(path);ip=disc.read_sector(disc.hd_track.lba);assert ip[:16]==b'SEGA SEGAKATANA '
 iso=Iso9660(disc);files=iso.files();record_path=ROOT/'reference/dreamcast_usa_input.json';record=json.loads(record_path.read_text());cache=ROOT/'cache/dreamcast/alpha3usa';cache.mkdir(parents=True,exist_ok=True)
 selected={}
 for name in ['/1ST_READ.BIN','/OP00.PAC','/MSEL.PAC','/SEL.PAC','/TITLE.PAC','/OPT.PAC','/END00.BIN','/END00.PAC','/WIN00.PAC']:
  data=iso.read_path(name);(cache/name[1:]).write_bytes(data);selected[name]=dict(bytes=len(data),sha256=hashlib.sha256(data).hexdigest())
 record.update(ip_header=ip[:256].decode('ascii','replace'),files=[dict(path=e.path,bytes=e.size,lba=e.lba)for e in files],selected=selected,status='Original USA donor privately readable; no player core changes')
 record_path.write_text(json.dumps(record,indent=2)+'\n');print(record['ip_header']);print(json.dumps(selected,indent=2));disc.close()
if __name__=='__main__':main()
