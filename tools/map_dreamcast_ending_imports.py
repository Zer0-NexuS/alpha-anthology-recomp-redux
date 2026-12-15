#!/usr/bin/env python3
"""Infer source-backed USA-to-Matching ending imports from paired native code.

Only matched original PC-relative literal loads vote; literal tables themselves
never vote. Ambiguous bindings are retained for explicit resolution, not guessed.
"""
import difflib,hashlib,json,struct
from collections import defaultdict,Counter
from pathlib import Path
from build_naomi_check import ROOT
BASE=0x8c800000;END=BASE+0x14000

def address(v):
 return 1 if 0x8c010000<=v<BASE else 2 if BASE<=v<END else 0

def tokens(data):
 words=list(struct.unpack('<'+'H'*(len(data)//2),data[:len(data)//2*2]));out=words.copy()
 for i in range(0,len(words)-1,2):
  kind=address(words[i]|words[i+1]<<16)
  if kind:out[i]=0x10000+kind*2;out[i+1]=0x10001+kind*2
 for i,word in enumerate(words):
  if out[i]>0xffff:continue
  if word>>12 in (9,13):out[i]=word&0xff00
  elif word>>12 in (10,11):out[i]=word&0xf000
  elif word>>8 in (0x89,0x8b,0x8d,0x8f,0xc7):out[i]=word&0xff00
 return words,out

def literals(data,words,at):
 word=words[at]
 if word>>12!=13:return None
 offset=((at*2+4)&~3)+(word&255)*4
 if offset+4>len(data):return None
 value=struct.unpack_from('<I',data,offset)[0]
 if address(value)!=1:return None
 return value,offset

def main():
 source=ROOT/'cache/dreamcast/zero3ms/endings';usa=ROOT/'cache/dreamcast/english_donor';votes=defaultdict(Counter);evidence=defaultdict(list);pairs=[]
 for p in sorted(source.glob('END*.BIN')):
  j=p.read_bytes();u=(usa/p.name).read_bytes();jw,jt=tokens(j);uw,ut=tokens(u)
  matcher=difflib.SequenceMatcher(None,ut,jt,autojunk=True);matched=0
  for block in matcher.get_matching_blocks():
   if block.size<12:continue
   for i in range(block.size):
    ui=block.a+i;ji=block.b+i
    a=literals(u,uw,ui);b=literals(j,jw,ji)
    if not a or not b or (uw[ui]&0xff00)!=(jw[ji]&0xff00):continue
    votes[a[0]][b[0]]+=1;matched+=1
    evidence[a[0]].append(dict(module=p.stem,usa_pc=hex(BASE+ui*2),matching_pc=hex(BASE+ji*2),usa_literal=hex(BASE+a[1]),matching_literal=hex(BASE+b[1]),matching_target=hex(b[0]),matched_block_words=block.size))
  pairs.append(dict(module=p.stem,matching_sha256=hashlib.sha256(j).hexdigest(),usa_sha256=hashlib.sha256(u).hexdigest(),matched_import_loads=matched))
 bindings=[];ambiguous=[]
 for value,counts in sorted(votes.items()):
  row=dict(usa=hex(value),candidates=[dict(matching=hex(k),votes=v)for k,v in counts.most_common()],evidence=evidence[value])
  if len(counts)==1:row['matching']=hex(next(iter(counts)));bindings.append(row)
  else:ambiguous.append(row)
 missing=defaultdict(set)
 for p in sorted(usa.glob('END*.BIN')):
  data=p.read_bytes()
  for at in range(0,len(data)-3,4):
   value=struct.unpack_from('<I',data,at)[0]
   if address(value)==1 and value not in votes:missing[value].add(p.stem)
 out=dict(source_pairs=pairs,unique_bindings=bindings,ambiguous=ambiguous,unmapped=[dict(usa=hex(k),modules=sorted(v))for k,v in sorted(missing.items())],runtime_decoder=False,automatic_conflict_guessing=False)
 (ROOT/'reference/dreamcast_ending_import_map.json').write_text(json.dumps(out,indent=2)+'\n');print('Unique source bindings',len(bindings),'ambiguous',len(ambiguous),'unmapped',len(missing))
 for r in ambiguous[:12]:print('AMBIGUOUS',r['usa'],r['candidates'])
 print('Unmapped',*[hex(x)for x in list(missing)[:24]])
if __name__=='__main__':main()
