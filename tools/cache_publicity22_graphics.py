#!/usr/bin/env python3
"""Immutable graphics delta over132. Exact bytes, no CPU resume data."""
import argparse,hashlib,json,struct,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def digest(b):return hashlib.sha256(b).hexdigest()
def main():
 p=argparse.ArgumentParser();p.add_argument('action',choices=['save','restore']);a=p.parse_args()
 base=ROOT/'cache/oracle/publicity/backgrounds132.zip';out=ROOT/'cache/oracle/publicity/projection133.zip';record=ROOT/'reference/publicity133_graphics_cache.json'
 if a.action=='restore':
  meta=json.loads(record.read_text());assert digest(out.read_bytes())==meta['sha256']
  with zipfile.ZipFile(out)as z,zipfile.ZipFile(base)as parent:
   m=json.loads(z.read('PROJECTION_MANIFEST.json'));assert digest(base.read_bytes())==m['parent_sha256']
   for row in m['files']:
    rel=Path(row['path']);assert not rel.is_absolute()and'..'not in rel.parts
    if row['kind']=='full':data=z.read(row['member'])
    else:
     data=bytearray(parent.read(row['base_path']));assert digest(data)==row['base_sha256']
     if row['kind']=='patch':
      b=z.read(row['member']);at=0
      while at<len(b):offset,length=struct.unpack_from('<II',b,at);at+=8;assert offset+length<=len(data);data[offset:offset+length]=b[at:at+length];at+=length
    assert len(data)==row['bytes']and digest(data)==row['sha256'];target=ROOT/rel;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
  print('Restored exact projected-camera graphics, images and traces above132. No CPU state is resumed.');return
 assert not out.exists()and not record.exists();files=[]
 work=ROOT/'build/publicity22'
 for folder in sorted(work.glob('live-stage*')):
  for f in sorted(folder.rglob('*')):
   if f.is_file()and f.suffix in ['.graphics','.png','.txt','.log']:files.append((f,Path(str(f.relative_to(ROOT)).replace('build/publicity22/live-stage','build/publicity20/valid-after-stage'))))
 for region in ['usa','japan']:
  folder=work/f'original-{region}'
  for f in sorted(folder.rglob('*')):
   if f.is_file()and f.suffix in ['.png','.txt','.log']:files.append((f,Path(str(f.relative_to(folder.parent)).replace('original-'+region,'build/publicity20/after-'+region+'-original',1))))
 rows=[];payloads={}
 with zipfile.ZipFile(base)as parent:
  for f,old in files:
   data=f.read_bytes();name=f.relative_to(ROOT).as_posix();row=dict(path=name,bytes=len(data),sha256=digest(data),kind='full',member='payload/'+name)
   if old.as_posix()in parent.namelist():
    old_data=parent.read(old.as_posix());row.update(base_path=old.as_posix(),base_sha256=digest(old_data))
    if data==old_data:row['kind']='copy';row.pop('member')
    elif f.suffix=='.graphics'and len(data)==len(old_data):
     import numpy as np
     where=np.flatnonzero(np.frombuffer(data,dtype=np.uint8)!=np.frombuffer(old_data,dtype=np.uint8));parts=[];start=last=int(where[0])
     for index in map(int,where[1:]):
      if index-last>16:parts.append(struct.pack('<II',start,last-start+1)+data[start:last+1]);start=index
      last=index
     parts.append(struct.pack('<II',start,last-start+1)+data[start:last+1]);payloads[row['member']]=b''.join(parts);row['kind']='patch'
   if row['kind']=='full':payloads[row['member']]=data
   rows.append(row)
 with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
  for name,data in payloads.items():z.writestr(name,data)
  z.writestr('PROJECTION_MANIFEST.json',json.dumps(dict(graphics_only=True,cpu_resume_permitted=False,parent_archive=base.relative_to(ROOT).as_posix(),parent_sha256=digest(base.read_bytes()),files=rows),indent=2)+'\n')
 with zipfile.ZipFile(out)as z:assert z.testzip()is None
 result=dict(path=out.relative_to(ROOT).as_posix(),bytes=out.stat().st_size,sha256=digest(out.read_bytes()),files=len(rows),parent_archive=base.relative_to(ROOT).as_posix());record.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
