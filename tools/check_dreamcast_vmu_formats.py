#!/usr/bin/env python3
"""Exercise every supported importer with an actual game-written system save."""
import hashlib,json,struct,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def entry(data):
 word=lambda p:struct.unpack_from('<H',data,p)[0]
 root=255*512;fat=word(root+0x46)*512;directory=word(root+0x4a)
 for n in range(word(root+0x4c)*16):
  p=(directory-n//16)*512+n%16*32
  if data[p]and data[p+4:p+16].rstrip(b'\0')==b'SFZ3_MT_.SYS':
   block=word(p+2);payload=b'';seen=set()
   for _ in range(word(p+24)):
    assert block<200 and block not in seen;seen.add(block);payload+=data[block*512:(block+1)*512];block=word(fat+block*2)
   assert block==0xfffa;return data[p:p+32],payload
 raise ValueError('Missing game-written system save')
def main():
 work=ROOT/'build/dreamcast_vmu_formats';work.mkdir(exist_ok=True);exe=work/'importer'
 subprocess.run(['g++','-std=c++20','-O2','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-I'+str(ROOT/'third_party/dream-recomp/runtime/include'),str(ROOT/'tests/dreamcast_vmu_import.cpp'),str(ROOT/'third_party/dream-recomp/runtime/src/maple/maple.cpp'),'-o',str(exe)],check=True)
 original=ROOT/'cache/validation/dreamcast/native-save-card.bin';original_sha=sha(original);metadata,payload=entry(original.read_bytes())
 (work/'SFZ3_MT_.SYS.vms').write_bytes(payload);(work/'SFZ3MT01.vms').write_bytes(payload)
 vmi=bytearray(108);vmi[80:88]=b'SFZ3MT01';vmi[88:100]=metadata[4:16];struct.pack_into('<I',vmi,104,len(payload));(work/'system.vmi').write_bytes(vmi)
 swapped=b''.join(payload[i:i+4][::-1]for i in range(0,len(payload),4));(work/'system.dci').write_bytes(metadata+swapped)
 rows=[]
 for label,path in [('whole-card',original),('VMS',work/'SFZ3_MT_.SYS.vms'),('VMI+VMS',work/'system.vmi'),('Nexus DCI',work/'system.dci')]:
  output=work/(label.replace('+','-')+'.bin');subprocess.run([str(exe),str(path),str(output)],check=True,capture_output=True)
  actual,decoded=entry(output.read_bytes());assert decoded==payload and actual[4:16]==metadata[4:16]
  rows.append(dict(format=label,payload_sha256=hashlib.sha256(decoded).hexdigest(),original_filename_preserved=True,card_sha256=sha(output),payload_byte_identical=True))
 assert sha(original)==original_sha
 r=dict(passed=True,original_native_game_save_sha256=original_sha,original_input_unchanged=True,formats=rows,importer_sha256=sha(exe),importer_header_sha256=sha(ROOT/'src/naomi/vmu_files.h'),game_cold_load_verified_separately=True,windows_execution=False)
 (ROOT/'evidence/dreamcast/vmu_format_checks.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
if __name__=='__main__':main()
