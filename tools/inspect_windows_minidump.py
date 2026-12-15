#!/usr/bin/env python3
"""Read x64 minidump thread PCs and module-relative offsets, without a GUI.

Stack words are only pointer candidates, not a reconstructed/unwound call stack.
"""
from pathlib import Path
import argparse,json,struct

def inspect(path):
 data=path.read_bytes()
 def read(fmt,at):
  size=struct.calcsize(fmt)
  if at<0 or at+size>len(data):raise ValueError('Minidump reference is outside the file')
  return struct.unpack_from(fmt,data,at)
 if data[:4]!=b'MDMP':raise ValueError('Not a Windows minidump')
 count,directory=read('<II',8)
 if count>256:raise ValueError('Too many minidump streams')
 streams={kind:(size,rva) for kind,size,rva in [read('<III',directory+i*12) for i in range(count)]}
 _,offset=streams[4];count,=read('<I',offset)
 if count>4096:raise ValueError('Too many modules')
 modules=[]
 for i in range(count):
  at=offset+4+i*108;base,size=read('<QI',at);name_rva,=read('<I',at+20);length,=read('<I',name_rva)
  if length>65536 or name_rva+4+length>len(data):raise ValueError('Invalid module name')
  name=data[name_rva+4:name_rva+4+length].decode('utf-16le',errors='replace').replace('\\','/').rsplit('/',1)[-1];modules.append(dict(base=base,end=base+size,name=name))
 def resolve(address):
  for module in modules:
   if module['base']<=address<module['end']:return dict(module=module['name'],offset=hex(address-module['base']))
  return None
 _,offset=streams[3];count,=read('<I',offset)
 if count>4096:raise ValueError('Too many threads')
 threads=[]
 for i in range(count):
  at=offset+4+i*48;tid,=read('<I',at);start,stack_size,stack_rva=read('<QII',at+24);context_size,context_rva=read('<II',at+40)
  if context_size<256:continue
  rsp,=read('<Q',context_rva+152);rip,=read('<Q',context_rva+248);row=dict(thread_id=tid,instruction=hex(rip),stack_pointer=hex(rsp),location=resolve(rip),module_pointer_candidates=[])
  if stack_size>4*1024*1024 or stack_rva+stack_size>len(data):raise ValueError('Invalid stack range')
  first=max(0,rsp-start)
  for byte in range(first,stack_size-7,8):
   address,=read('<Q',stack_rva+byte);module=resolve(address)
   if module:row['module_pointer_candidates'].append(dict(stack_address=hex(start+byte),**module))
   if len(row['module_pointer_candidates'])>=96:break
  threads.append(row)
 return dict(format='Windows x64 minidump',source_filename=path.name,module_count=len(modules),threads=threads,stack_scan_is_not_an_unwind=True)

def main():
 parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('dump',type=Path);parser.add_argument('--output',type=Path);args=parser.parse_args();text=json.dumps(inspect(args.dump),indent=2)+'\n'
 if args.output:args.output.write_text(text)
 else:print(text,end='')
if __name__=='__main__':main()
