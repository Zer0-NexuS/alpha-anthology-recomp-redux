#!/usr/bin/env python3
"""Recover the exact original USA donor from the owner's two restored RARs."""
import argparse,ctypes as C,ctypes.util,hashlib,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser();p.add_argument('--matching',action='store_true');args=p.parse_args()
 stem='Street Fighter Zero 3 Saikyo-ryu Dojo for Matching Service (Japan)'if args.matching else'Street Fighter Alpha 3 (USA)'
 folder=ROOT.parent/('upload/dreamcast'if args.matching else'upload/dreamcast-usa');names=[folder/(stem+f'.part{i}.rar')for i in [1,2]]
 expected=['e6b35bb70e66480f9000d79165846a35266473134db3236c8acbd9360f44f803','0c013bda6b9d789fdccb459d365951a3b6d87a218f06eb9ce3584d26ae4cb5a4']
 if args.matching:expected=['19851b9795dfe7a7d9f974ebdd98d6bc333535b0c32604af236513057c5cbb58','dbffae50c3f24f6c5c2a378a0b1038288fa870628235a9adbf162a042af2b24a']
 expectedSize=560035798 if args.matching else 672511547
 expectedHash='d60f16f10df8b32da04b7c7bcc2e4a4a7b8e24dea7a1918f892b7c4748fa19ac'if args.matching else'1680185284880cd20a2d17d7294b62e15413965257f401bed82923106c671971'
 for p,digest in zip(names,expected):
  with p.open('rb')as f:assert hashlib.file_digest(f,'sha256').hexdigest()==digest
 lib=C.CDLL(ctypes.util.find_library('archive'))
 for name,signature,ret in [('archive_read_new',[],C.c_void_p),('archive_read_support_filter_all',[C.c_void_p],C.c_int),('archive_read_support_format_all',[C.c_void_p],C.c_int),('archive_read_open_filenames',[C.c_void_p,C.POINTER(C.c_char_p),C.c_size_t],C.c_int),('archive_read_next_header',[C.c_void_p,C.POINTER(C.c_void_p)],C.c_int),('archive_entry_pathname',[C.c_void_p],C.c_char_p),('archive_entry_size',[C.c_void_p],C.c_int64),('archive_entry_filetype',[C.c_void_p],C.c_uint),('archive_read_data',[C.c_void_p,C.c_void_p,C.c_size_t],C.c_ssize_t),('archive_read_free',[C.c_void_p],C.c_int),('archive_error_string',[C.c_void_p],C.c_char_p),('archive_version_string',[],C.c_char_p)]:
  fn=getattr(lib,name);fn.argtypes=signature;fn.restype=ret
 archive=lib.archive_read_new();assert archive
 def checked(status):
  if status<0:raise RuntimeError((lib.archive_error_string(archive)or b'Archive read failed').decode())
 output=folder/'extracted'/(stem+'.chd');output.parent.mkdir(parents=True,exist_ok=True);pending=output.with_suffix('.partial.chd');found=False
 try:
  checked(lib.archive_read_support_filter_all(archive));checked(lib.archive_read_support_format_all(archive));paths=(C.c_char_p*3)(*(str(p).encode()for p in names),None);checked(lib.archive_read_open_filenames(archive,paths,1<<20));entry=C.c_void_p();buffer=C.create_string_buffer(1<<20)
  while True:
   result=lib.archive_read_next_header(archive,C.byref(entry))
   if result==1:break
   checked(result);name=lib.archive_entry_pathname(entry).decode();size=lib.archive_entry_size(entry)
   if lib.archive_entry_filetype(entry)==0o040000:continue
   assert not found and Path(name).name==output.name and size==expectedSize,(name,size)
   digest=hashlib.sha256();count=0
   with pending.open('wb')as f:
    while True:
     n=lib.archive_read_data(archive,buffer,len(buffer));checked(n)
     if not n:break
     count+=n;assert count<=size;data=buffer.raw[:n];digest.update(data);f.write(data)
   assert count==size and digest.hexdigest()==expectedHash
   found=True
  assert found;pending.replace(output)
  report=dict(original_parts_sha256=expected,chd_sha256=digest.hexdigest(),bytes=count,archive_reader=lib.archive_version_string().decode(),original_crc_and_sha_verified=True,donor_parts_retained=True)
  target=ROOT/'evidence/dreamcast15';target.mkdir(parents=True,exist_ok=True);(target/('Matching_Media_Recovery.json'if args.matching else'USA_Donor_Recovery.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
 finally:lib.archive_read_free(archive)
if __name__=='__main__':main()
