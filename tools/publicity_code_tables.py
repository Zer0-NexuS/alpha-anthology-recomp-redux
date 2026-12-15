"""Close proven original relative and PC-indexed absolute callback tables."""
import re,sys

def mixed_tables(mem,insns,limit):
 rows=[]
 for at,insn in sorted(insns.items()):
  if insn.flow not in ('jump','calli')or not insn.text.startswith(('jmp $','jsr $'))or '(pc,'not in insn.text:continue
  base=int(insn.text[5:insn.text.index('(')],16)
  if base+2>len(mem):continue
  pos=base;end=base+1024;bounded=False;targets=[];zero_slots=[]
  while pos+2<=end:
   offset=int.from_bytes(mem[pos:pos+2],'big',signed=True)
   # An unused state slot is zero, not executable code at the table's own
   # data address. Keep scanning the forward-bounded original table.
   if offset==0:zero_slots.append((pos-base)//2);pos+=2;continue
   target=base+offset
   if target&1 or target<0x400 or target>=limit or abs(target-base)>0x4000:break
   targets.append(target);pos+=2
   if target>=base:end=min(end,target);bounded=True
  # A forward code entry bounds the entire table exactly. All-backward or
  # unterminated data is left to the existing, separately retained code map.
  if bounded and pos==end and len(targets)>=2:rows.append(dict(kind='bounded_relative',instruction=at,table=base,bytes=mem[base:end].hex(),unused_zero_slots=zero_slots,targets=targets))
 return rows

def absolute_tables(mem,insns,limit):
 rows=[]
 for at,insn in sorted(insns.items()):
  match=re.fullmatch(r'movea\.l \$([0-9A-Fa-f]+)\(pc,[^)]*\),a([0-7])',insn.text)
  if not match:continue
  following=insns.get(at+insn.length)
  # A code-pointer load followed immediately by a jump/call through that
  # same register proves the table's purpose; arbitrary data is not scanned.
  if not following or following.text not in (f'jmp (a{match[2]})',f'jsr (a{match[2]})'):continue
  base=int(match[1],16);pos=base;targets=[]
  while pos+4<=min(len(mem),base+1024):
   target=int.from_bytes(mem[pos:pos+4],'big')
   if target&1 or target<0x400 or target>=limit:break
   targets.append(target);pos+=4
  if len(targets)>=2:rows.append(dict(kind='absolute_pc_indexed',instruction=at,dispatch=following.addr,table=base,bytes=mem[base:pos].hex(),targets=targets))
 return rows

def close_mixed_tables(mem,entries,guesses,tools,limit=0x100000):
 sys.path.insert(0,str(tools));import recomp
 entries=set(entries)
 for _ in range(8):
  insns,_,_=recomp.discover(mem,entries|set(guesses),limit)
  rows=mixed_tables(mem,insns,limit)+absolute_tables(mem,insns,limit);extra={t for row in rows for t in row['targets']}-entries
  if not extra:return sorted(entries),rows
  entries.update(extra)
 raise RuntimeError('CP Changer native callback closure did not converge')
