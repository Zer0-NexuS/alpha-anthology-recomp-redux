"""Independent bounded original Upper source vectors; no player integration claim."""
import hashlib,itertools,json,struct
from pathlib import Path
from verified_module import ROOT,load_module
from verify_training_dispatch import TrainingKernel

def main():
 _,module=load_module(350);sha=lambda b:hashlib.sha256(b).hexdigest()
 assert sha(module)=='da459df4a2fe73b4ad12253938ba10b0b1c4e8710a167566cb78423833491c8d'
 native,saved=0x1008000,0x2000000;offsets=[0xa0,0xa1,0xa2,0xa3,0xde,0xdf,0xa4,0xbb,0x98];maxima=[7,3,4,4,2,2,1]
 scalar=bytearray(b'UPNSCL01'+struct.pack('<I',14400));cases=0
 for values in itertools.product(*(range(n+1)for n in maxima)):
  k=TrainingKernel(module);k.store(0x70001114,native,4);k.store(0x19e438,saved,4)
  for n,value in enumerate(values):k.store(saved+0xf5c+n,value,1)
  secondary=(cases*53+37)&255;k.store(saved+0xf63,secondary,1);k.run(0x5f79bc,0x5f7a8c,stop_at_end=True)
  result=bytes(k.load(native+o,1)for o in offsets);assert result==bytes(values)+bytes([secondary,1]);scalar+=bytes(values)+bytes([secondary])+result;cases+=1
 (ROOT/'cache/tests/upper_scalar_vectors182.bin').write_bytes(scalar)
 flag=bytearray(b'UPNFLG01'+struct.pack('<I',17*256));readers=[]
 for reader in range(17):
  at=0x5f8020+reader*0x30;byte,bit=divmod(reader,6);displacement=-0x3c59+byte;mask=1<<bit
  assert struct.unpack_from('<I',module,at-0x1f0000+8)[0]==0x8042c3a7+byte
  assert struct.unpack_from('<I',module,at-0x1f0000+20)[0]==0x30420000|mask
  for value in range(256):
   k=TrainingKernel(module);k.store(0x70001114,native,4);k.r[31]=0xbadf00;k.store(native+displacement,value,1);assert k.run(at,at+0x28)==0xbadf00
   result=k.load(0x70001150,4);assert result==value&mask;flag+=bytes([reader,value,result,mask])
  readers.append({'source':f'{at:X}','saved':f'{0xf66+byte:X}','native_byte':f'{((0xff8000+displacement)^1):X}','mask':mask})
 (ROOT/'cache/tests/upper_extra_source_vectors182.bin').write_bytes(flag)
 derived=[]
 for value in range(256):
  k=TrainingKernel(module);k.store(0x70001114,native,4);k.store(native-0x3c8a,value,1);k.store(native+0xbb,0xa5,1);k.call_ranges={0x2146b0:0x2146d8};k.run(0x5f7ad4,0x5f7b08,stop_at_end=True)
  result=k.load(native+0xbb,1);assert result==int(not(value&128));derived.append(result)
 versus=[]
 for p1,p2 in itertools.product(range(2),repeat=2):
  k=TrainingKernel(module);k.store(0x70001114,native,4);k.store(0x19e438,saved,4);k.store(saved+0xf64,p1,1);k.store(saved+0xf65,p2,1);k.run(0x5ff328,0x5ff358,stop_at_end=True)
  assert k.load(native-0x3cf0,1)==p1 and k.load(native-0x3cef,1)==p2;versus.append([p1,p2])
 source=module[0x6f6b30-0x1f0000:0x6f6b30-0x1f0000+0x8750];native_program=(ROOT/'cache/anthology/recovered_ro5/program.bin').read_bytes()
 swap=bytes(v for n in range(0,len(source),2)for v in source[n:n+2][::-1]);assert swap==native_program[0x18ce70:0x18ce70+len(source)]
 proof={'module':350,'module_sha256':sha(module),'scalar_source':['5F79BC','5F7A8C'],'scalar_cases':cases,'scalar_maxima':maxima,'scalar_vector_sha256':sha(scalar),'extra_readers':readers,'extra_vector_cases':4352,'extra_vector_sha256':sha(flag),'secondary_source':['5F7AD4','5F7B08'],'secondary_reader':'2146B0','secondary_saved':'F70','secondary_native':'FF4377','secondary_mask':128,'secondary_cases':256,'versus_source':['5FF328','5FF358'],'versus_native':['FF4311','FF4310'],'versus_cases':versus,'secondary_results_sha256':sha(bytes(derived)),'original_palette_span':['6F6B30','6FF280'],'native_program_palette':'18CE70','palette_bytes':len(source),'palette_unchanged_native_source_exact':True,'palette_sha256':sha(source),'palette_import_source':['5F7DA4','5F7E84'],'palette_counter_register':23,'own_controller_action_table':'60AD40','own_controller_physical_table':'60AD30','own_controller_rapid_phase':'9A0190','rejected_controller_leads':['624890','6248A0','9A0880'],'source_execution_only':True,'production_core_verified':False,'generator_sha256':sha(Path(__file__).read_bytes())}
 (ROOT/'evidence/upper182/Original_Upper_Data_Oracle.json').write_text(json.dumps(proof,indent=2)+'\n');print(json.dumps(proof,indent=2))
if __name__=='__main__':main()
