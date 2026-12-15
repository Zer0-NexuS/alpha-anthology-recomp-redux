"""Export a checked policy save to a NEW version1 file for a Source181 rollback.

Never overwrite either the input or an existing output. All original0x3000
image bytes are preserved; only policy metadata is removed in the new copy.
"""
import argparse,hashlib,json,os,struct,tempfile
from pathlib import Path
from verified_module import ROOT

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--input',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();src=a.input.resolve(strict=True);dst=a.output.resolve()
 if src==dst or dst.exists():raise ValueError('Recovery requires a new, separate output file')
 data=src.read_bytes()
 if len(data)>=9 and data[:8]==b'AANOPT01'and data[8]==3:raise ValueError('Title-bound saves cannot be downgraded to a shared save; input was left untouched')
 resident=(ROOT/'cache/menu/native-options/resident.module').read_bytes()
 if len(data)not in(80+0x3000,84+0x3000)or data[:8]!=b'AANOPT01'or data[8]not in(1,2)or any(data[9:12])or any(data[14:16])or data[16:48]!=hashlib.sha256(resident).digest():raise ValueError('Wrong native save source identity/format')
 prefix=4 if data[8]==2 else 0
 if len(data)!=80+prefix+0x3000 or struct.unpack_from('<I',data,12)[0]!=0x3000+prefix or hashlib.sha256(data[80:]).digest()!=data[48:80]:raise ValueError('Native save size/checksum differs')
 flags=struct.unpack_from('<I',data,80)[0]if prefix else 0
 if flags&~1:raise ValueError('Unknown policy; use a matching newer recovery tool')
 image=data[80+prefix:];header=bytearray(data[:80]);struct.pack_into('<II',header,8,1,0x3000);header[48:80]=hashlib.sha256(image).digest();out=bytes(header)+image
 fd,pending=tempfile.mkstemp(prefix=dst.name+'.partial-',dir=dst.parent)
 try:
  with os.fdopen(fd,'wb')as f:f.write(out);f.flush();os.fsync(f.fileno())
  os.link(pending,dst) # Exclusive atomic commit; an existing destination fails.
 finally:os.unlink(pending)
 assert dst.read_bytes()==out and src.read_bytes()==data
 print(json.dumps({'input':str(src),'input_sha256':hashlib.sha256(data).hexdigest(),'output':str(dst),'output_sha256':hashlib.sha256(out).hexdigest(),'original_image_bytes_exact':True,'removed_policy_flags':flags,'input_preserved':True,'existing_output_never_overwritten':True},indent=2))
if __name__=='__main__':main()
