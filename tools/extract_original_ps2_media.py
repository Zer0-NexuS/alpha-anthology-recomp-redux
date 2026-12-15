"""Read the five protected original PS2 RAR volumes into a private CHD cache."""
from hashlib import sha256
import argparse,ctypes as C,ctypes.util,hashlib,json,os
from pathlib import Path,PurePosixPath
PARTS=[('985c16e8edc56b32ef4151706c94f6aa1de1579cff9d0345d6f719503f68b632',367001600),('b9e85b9c6cbfa6293b567b42390ff5b8c23d5242a6fb4e717e2cb30eb570e874',367001600),('38b3f619b0c1fef4d592f560a089390597eb176d1d135f04dee180f69c74f5bf',367001600),('0b2fb7feb0cbf5c60b911873937f3300a25577c260f30a24e975f3643644117f',367001600),('8fa53337ad60608a8892a8c04030a6eef6b7210723521a73fca6caccdcfb027e',196978771)]
def sha(p):
 with p.open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--source-dir',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--record',type=Path,required=True);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
 files=[];rows=[]
 for i,(id_hash,size)in enumerate(PARTS,1):
  path=a.source_dir/f'Street Fighter Alpha Anthology (USA).part{i}.rar';assert path.stat().st_size==size
  source_id=os.getxattr(path,'user.library-file-id')
  assert sha256(source_id).hexdigest()==id_hash
  files.append(path);rows.append(dict(name=path.name,library_file_id=source_id.decode(),bytes=size,sha256=sha(path)))
 lib=C.CDLL(ctypes.util.find_library('archive'))
 def api(name,args,result):
  f=getattr(lib,name);f.argtypes=args;f.restype=result;return f
 ptr=C.c_void_p;new=api('archive_read_new',[],ptr);filters=api('archive_read_support_filter_all',[ptr],C.c_int);formats=api('archive_read_support_format_all',[ptr],C.c_int)
 open_=api('archive_read_open_filenames',[ptr,C.POINTER(C.c_char_p),C.c_size_t],C.c_int);next_=api('archive_read_next_header',[ptr,C.POINTER(ptr)],C.c_int);data_=api('archive_read_data_block',[ptr,C.POINTER(ptr),C.POINTER(C.c_size_t),C.POINTER(C.c_int64)],C.c_int)
 pathname=api('archive_entry_pathname',[ptr],C.c_char_p);size_=api('archive_entry_size',[ptr],C.c_int64);skip=api('archive_read_data_skip',[ptr],C.c_int);error=api('archive_error_string',[ptr],C.c_char_p);free=api('archive_read_free',[ptr],C.c_int)
 handle=new();assert handle;headers=[];outputs=[]
 def need(status):
  if status<0:raise RuntimeError((error(handle)or b'Archive read failed').decode(errors='replace'))
 try:
  need(filters(handle));need(formats(handle));names=(C.c_char_p*(len(files)+1))(*[os.fsencode(f)for f in files],None);need(open_(handle,names,65536));print('Original RAR volume sizes, identities and hashes recorded',flush=True)
  while True:
   entry=ptr();status=next_(handle,C.byref(entry))
   if status==1:break
   need(status);name=pathname(entry).decode('utf-8');rel=PurePosixPath(name);assert not rel.is_absolute()and'..'not in rel.parts and'\\'not in name and':'not in name
   length=size_(entry);headers.append(dict(path=name,bytes=length));print('Original archive member:',name,length,flush=True)
   if rel.suffix.lower()!='.chd':need(skip(handle));continue
   target=a.output/'anthology_original.chd';partial=a.output/'anthology_original.partial.chd';assert not target.exists()and not partial.exists()
   total=0;reported=0
   with partial.open('xb')as f:
    while True:
     buffer=ptr();count=C.c_size_t();offset=C.c_int64();status=data_(handle,C.byref(buffer),C.byref(count),C.byref(offset))
     if status==1:break
     need(status);assert offset.value==total and count.value<=length-total
     f.write(C.string_at(buffer,count.value));total+=count.value
     if total-reported>=256*1024*1024:reported=total;print('CHD bytes decoded:',total,flush=True)
   assert total==length and partial.stat().st_size==length
   digest=sha(partial);partial.replace(target);outputs.append(dict(original_member=name,path=str(target),bytes=length,sha256=digest))
  assert len(outputs)==1
 finally:free(handle)
 a.record.parent.mkdir(parents=True,exist_ok=True);a.record.write_text(json.dumps(dict(original_volumes=rows,archive_members=headers,outputs=outputs,originals_modified=False),indent=2)+'\n');print(json.dumps(outputs,indent=2))
if __name__=='__main__':main()
