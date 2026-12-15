#!/usr/bin/env python3
"""Verify the supplied standard translation and flatten its VCDIFF byte map.

Development tool only. RFC 3284 default code table and address caches:
https://www.rfc-editor.org/rfc/rfc3284.html
The player consumes direct source/literal/fill spans, never a delta decoder
or a chain of target-to-target copies. Original game data is still required.
"""
import argparse,bisect,hashlib,json,struct,zipfile,zlib
from pathlib import Path
from saturn_disc import RawChd,parse_track
ROOT=Path(__file__).resolve().parents[1]
SOURCE_MD5='e9088a83e44b0ed2500597328a1eb391'
TARGET_MD5='2aad2dbfcff8fcacefcb7b1a899d43c7'

class Reader:
 def __init__(self,data):self.data=data;self.at=0
 def take(self,n):
  if n<0 or n>len(self.data)-self.at:raise ValueError('Truncated VCDIFF section')
  b=self.data[self.at:self.at+n];self.at+=n;return b
 def byte(self):return self.take(1)[0]
 def integer(self):
  v=0
  for _ in range(10):
   b=self.byte();v=(v<<7)|(b&127)
   if not b&128:return v
  raise ValueError('VCDIFF integer overflow')
 def done(self):return self.at==len(self.data)

def code_table():
 t=[(('RUN',0,0),)]
 t += [(('ADD',n,0),) for n in range(18)]
 for m in range(9):t += [(('COPY',n,m),) for n in [0,*range(4,19)]]
 for m in range(6):
  for a in range(1,5):
   for c in range(4,7):t.append((('ADD',a,0),('COPY',c,m)))
 for m in range(6,9):
  for a in range(1,5):t.append((('ADD',a,0),('COPY',4,m)))
 for m in range(9):t.append((('COPY',4,m),('ADD',1,0)))
 assert len(t)==256
 return t

class Track:
 def __init__(self,path):
  self.raw=RawChd(path);tracks=[parse_track(s) for s in self.raw.metadata]
  if tracks[0]['type']!='MODE1_RAW' or tracks[0]['pregap']:raise ValueError('Expected original zero-pregap raw data track')
  self.frames=tracks[0]['frames'];self.size=self.frames*2352
 def read(self,offset,size):
  if offset<0 or size<0 or offset+size>self.size:raise ValueError('Source copy outside original data track')
  out=bytearray()
  while size:
   frame,local=divmod(offset,2352);n=min(size,2352-local)
   out.extend(self.raw.raw(frame*2448+local,n));offset+=n;size-=n
  return bytes(out)

class FlatMap:
 def __init__(self,source):self.source=source;self.spans=[];self.starts=[];self.size=0;self.literals=bytearray()
 def append(self,kind,ref,size):
  if not size:return
  if size<0 or size>0xffffffff:raise ValueError('Patch span size outside bounds')
  if self.spans:
   k,r,n=self.spans[-1]
   if k==kind and ((kind==2 and r==ref) or (kind!=2 and r+n==ref)) and n+size<=0xffffffff:
    self.spans[-1]=(k,r,n+size);self.size+=size;return
  self.starts.append(self.size);self.spans.append((kind,ref,size));self.size+=size
 def literal(self,data):
  ref=len(self.literals);self.literals.extend(data);self.append(1,ref,len(data))
 def pieces(self,offset,size):
  if offset<0 or size<0 or offset+size>self.size:raise ValueError('Forward or out-of-range target copy')
  at=bisect.bisect_right(self.starts,offset)-1
  while size:
   kind,ref,n=self.spans[at];local=offset-self.starts[at];take=min(size,n-local)
   yield kind,ref if kind==2 else ref+local,take
   offset+=take;size-=take;at+=1
 def copy(self,offset,size):
  # Snapshot before appending: merging spans must not change this iteration.
  for kind,ref,n in list(self.pieces(offset,size)):self.append(kind,ref,n)
 def read(self,offset,size):
  result=bytearray()
  for kind,ref,n in self.pieces(offset,size):
   result.extend(self.source.read(ref,n) if kind==0 else self.literals[ref:ref+n] if kind==1 else bytes([ref])*n)
  return bytes(result)

def decode(patch,source,target_path):
 reader=Reader(patch)
 if reader.take(5)!=b'\xd6\xc3\xc4\0\0':raise ValueError('Expected default VCDIFF table without secondary compression')
 table=code_table();flat=FlatMap(source);target_hash=hashlib.md5();windows=0;max_window=0
 with target_path.open('wb') as target:
  while not reader.done():
   flags=reader.byte()
   if flags&~7 or flags&3==3:raise ValueError('Unsupported VCDIFF window flags')
   source_length=source_position=0
   if flags&3:source_length=reader.integer();source_position=reader.integer()
   delta_size=reader.integer();delta=Reader(reader.take(delta_size));target_length=delta.integer()
   if target_length>32*1024*1024:raise ValueError('Unbounded VCDIFF target window')
   if delta.byte():raise ValueError('Secondary compression is not enabled in this patch')
   nd,ni,na=delta.integer(),delta.integer(),delta.integer();checksum=delta.take(4) if flags&4 else None
   data,inst,addr=Reader(delta.take(nd)),Reader(delta.take(ni)),Reader(delta.take(na))
   if not delta.done():raise ValueError('VCDIFF section lengths disagree')
   src=source.read(source_position,source_length) if flags&1 else flat.read(source_position,source_length) if flags&2 else b''
   out=bytearray();base=flat.size;near=[0]*4;same=[0]*768;next_near=0
   while not inst.done():
    for kind,size,mode in table[inst.byte()]:
     size=size or inst.integer()
     if not size or size>target_length-len(out):raise ValueError('Invalid VCDIFF instruction extent')
     if kind=='ADD':
      value=data.take(size);out.extend(value);flat.literal(value)
     elif kind=='RUN':
      value=data.byte();out.extend(bytes([value])*size);flat.append(2,value,size)
     else:
      here=source_length+len(out)
      a=addr.integer() if mode==0 else here-addr.integer() if mode==1 else near[mode-2]+addr.integer() if mode<6 else same[(mode-6)*256+addr.byte()]
      if a<0 or a>=here:raise ValueError('Invalid VCDIFF copy address')
      near[next_near]=a;next_near=(next_near+1)%4;same[a%768]=a
      while size:
       if a<source_length:
        n=min(size,source_length-a);out.extend(src[a:a+n])
        if flags&1:flat.append(0,source_position+a,n)
        else:flat.copy(source_position+a,n)
       else:
        rel=a-source_length;distance=len(out)-rel
        if distance<=0:raise ValueError('Forward VCDIFF target address')
        n=size;pattern=bytes(out[rel:]);value=(pattern*((n+distance-1)//distance))[:n]
        if value.count(value[0])==len(value):flat.append(2,value[0],n)
        else:
         remaining=n;at=base+rel
         while remaining:
          take=min(remaining,distance);flat.copy(at,take);remaining-=take
        out.extend(value)
       a+=n;size-=n
   if len(out)!=target_length or not data.done() or not addr.done():raise ValueError('VCDIFF window consumption differs')
   if checksum and int.from_bytes(checksum,'big')!=zlib.adler32(out):raise ValueError('VCDIFF Adler checksum differs')
   target.write(out);target_hash.update(out);windows+=1;max_window=max(max_window,len(out))
   if windows%50==0:print(f'PATCH window={windows} bytes={flat.size} spans={len(flat.spans)}',flush=True)
 return flat,dict(windows=windows,max_window_bytes=max_window,target_md5=target_hash.hexdigest())

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--disc',type=Path,required=True);p.add_argument('--patch',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--work',type=Path,default=ROOT/'build/saturn_translation');a=p.parse_args();a.work.mkdir(parents=True,exist_ok=True)
 source=Track(a.disc);digest=hashlib.md5();source_sha=hashlib.sha256()
 try:
  for offset in range(0,source.size,1024*1024):
   part=source.read(offset,min(1024*1024,source.size-offset));digest.update(part);source_sha.update(part)
  if digest.hexdigest()!=SOURCE_MD5:raise ValueError('Original data-track MD5 does not match the supplied patch')
  print('ORIGINAL_TRACK_CHECKSUM passed',flush=True)
  patch=a.patch.read_bytes();target=a.work/'english-track1.bin';flat,report=decode(patch,source,target)
  if report['target_md5']!=TARGET_MD5:raise ValueError('Patched data-track MD5 differs from the patch author\'s expected result')
  # Independently read the flattened one-pass mapping and compare it with the
  # canonical target checksum; no target-to-target dependency is serialized.
  check=hashlib.md5()
  for at in range(0,flat.size,1024*1024):check.update(flat.read(at,min(1024*1024,flat.size-at)))
  if check.hexdigest()!=TARGET_MD5:raise ValueError('Flattened source/literal/fill map differs from decoded translation')
  packed=zlib.compress(flat.literals,9);header=struct.pack('<8sQQIIII16s16s32s32s',b'ASPATCH2',source.size,flat.size,len(flat.spans),len(flat.literals),len(packed),0,bytes.fromhex(SOURCE_MD5),bytes.fromhex(TARGET_MD5),hashlib.sha256(patch).digest(),source_sha.digest())
  a.output.parent.mkdir(parents=True,exist_ok=True)
  with a.output.open('wb') as out:
   out.write(header)
   for kind,ref,n in flat.spans:out.write(struct.pack('<QII',ref,n,kind))
   out.write(packed)
  report.update(passed=True,source_md5=SOURCE_MD5,source_sha256=source_sha.hexdigest(),source_bytes=source.size,target_bytes=flat.size,spans=len(flat.spans),literal_bytes=len(flat.literals),compressed_literal_bytes=len(packed),patch_bytes=a.output.stat().st_size,sha256=hashlib.sha256(a.output.read_bytes()).hexdigest(),patch_source_sha256=hashlib.sha256(patch).hexdigest(),single_pass_runtime_map=True,target_copy_chains=0,unlocked_characters_patch=False,windows_runtime_tested=False)
  identity=bytes.fromhex(report['sha256']);text='#pragma once\n/* Verified supplied Lemongrwab 3.0b standard patch; no character unlocks. */\nstatic const unsigned char alpha_translation_pack_sha256[32]={'+','.join(str(b) for b in identity)+'};\n';(ROOT/'src/saturn/translation_identity.h').write_text(text)
  (ROOT/'evidence/saturn_translation_patch.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
 finally:source.raw.close()
if __name__=='__main__':main()
