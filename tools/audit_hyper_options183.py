"""Independent original Hyper settings/flags/versus/extended-data vectors."""
import hashlib,itertools,json,struct
from pathlib import Path
from verified_module import ROOT,load_module
from verify_training_dispatch import TrainingKernel

def main():
 _,module=load_module(544);sha=lambda b:hashlib.sha256(b).hexdigest()
 assert sha(module)=='4ae0a7353287d5bdc3cbf915b6ef50765a66dcdeb18dce4ef0582dbc58ef9f43'
 native,saved=0x1008000,0x2000000;maxima=[7,3,4,4,2]
 scalars=bytearray(b'HYNSCL01'+struct.pack('<I',2400));cases=0
 for values in itertools.product(*(range(n+1)for n in maxima)):
  opaque=[(cases*53+19)&255,(cases*29+7)&255,(cases*73+31)&255]
  k=TrainingKernel(module);k.store(0x70001114,native,4);k.store(0x19e438,saved,4)
  for n,v in enumerate([*values,*opaque]):k.store(saved+0x1f9c+n,v,1)
  k.run(0x218c48,0x218d18,stop_at_end=True)
  result=bytes(k.load(native+o,1)for o in [0xa0,0xa1,0xa2,0xa3,0xde,0xdf,0xa4,0xbb,0x98])
  assert result==bytes([*values,*opaque,1]);scalars+=bytes([*values,*opaque])+result;cases+=1
 assert cases==2400
 vectors=ROOT/'cache/tests';vectors.mkdir(parents=True,exist_ok=True);(vectors/'hyper_scalar_vectors183.bin').write_bytes(scalars)
 flags=bytearray(b'HYNFLG01'+struct.pack('<I',17*256));readers=[]
 for reader in range(17):
  at=0x219140+reader*0x30;mask=1<<(reader%6);disp=0xc3ba+reader//6
  assert struct.unpack_from('<I',module,at-0x1f0000+8)[0]==0x80420000|disp
  assert struct.unpack_from('<I',module,at-0x1f0000+20)[0]==0x30420000|mask
  for value in range(256):
   k=TrainingKernel(module);k.store(0x70001114,native,4);k.store(native+disp-65536,value,1);k.r[31]=0xbadf00
   assert k.run(at,at+0x28)==0xbadf00
   result=k.load(0x70001150,4);assert result==value&mask;flags+=bytes([reader,value,result,mask])
  readers.append({'source':f'{at:X}','saved_offset':f'{0x1fa6+reader//6:X}','native_byte':f'{((0xff8000+disp-65536)^1):X}','mask':mask})
 (vectors/'hyper_extra_source_vectors183.bin').write_bytes(flags)
 secondary=[]
 for value in range(256):
  k=TrainingKernel(module);k.store(0x70001114,native,4);k.store(native-0x3c8a,value,1);k.call_ranges={0x2147f0:0x214818}
  k.run(0x218d60,0x218d94,stop_at_end=True);result=k.load(native+0xbb,1);assert result==int(not(value&128));secondary.append(result)
 versus=[]
 for a,b in itertools.product(range(2),repeat=2):
  k=TrainingKernel(module);k.store(0x70001114,native,4);k.store(0x19e438,saved,4);k.store(saved+0x1fa4,a,1);k.store(saved+0x1fa5,b,1)
  k.run(0x21f9f8,0x21fa28,stop_at_end=True);assert k.load(native-0x3cf0,1)==a and k.load(native-0x3cef,1)==b;versus.append([a,b])
 extended=bytearray(b'HYNADD01'+struct.pack('<I',128))
 for seed in range(128):
  player=bytes((seed*53+n*29)&255 for n in range(32));masks=[(seed*739+271)&65535,(seed*997+31)&65535];mode=[255,0,1][seed%3]
  k=TrainingKernel(module);k.store(0x70001114,native,4);k.store(0x19e438,saved,4)
  for n,v in enumerate(player):k.store(saved+0x134+n,v,1)
  for n,v in enumerate(masks):k.store(saved+0x158+n*2,v,2)
  k.store(saved+0x1fab,mode,1);k.run(0x218db4,0x218ebc,stop_at_end=True)
  output=bytes(k.load(native-0x3c84+n,1)for n in range(32))+struct.pack('<HHB',k.load(native-0x3c50,2),k.load(native-0x3c4e,2),k.load(native-0x3c4c,1))
  inputs=player+struct.pack('<HHB',*masks,mode);assert output==inputs;extended+=inputs+output
 (vectors/'hyper_extended_vectors183.bin').write_bytes(extended)
 report={'source_module':544,'source_sha256':sha(module),'scalar_source':['218C48','218D18'],'scalar_cases':2400,'visible_scalar_maxima':maxima,'opaque_saved_scalar_bytes':['1FA1','1FA2','1FA3'],'scalar_vector_sha256':sha(scalars),'extra_readers':readers,'extra_vector_cases':4352,'extra_vector_sha256':sha(flags),'secondary_source':['218D60','218D94'],'secondary_reader':'2147F0','secondary_saved':'1FB0','secondary_native':'FF4377','secondary_mask':128,'secondary_cases':256,'secondary_results_sha256':sha(bytes(secondary)),'versus_source':['21F9F8','21FA28'],'versus_cases':versus,'extended_source':['218DB4','218EBC'],'extended_cases':128,'extended_player_saved':['134','154'],'extended_player_native':['FF437C','FF439C'],'player_mask_saved':['158','15A'],'player_mask_native':['FF43B0','FF43B2'],'mode_saved':'1FAB','mode_native':'FF43B5','valid_UI_mode_bytes':[255,0,1],'extended_vector_sha256':sha(extended),'source_execution_only':True,'production_core_verified':False,'generator_sha256':sha(Path(__file__).read_bytes())}
 (ROOT/'evidence/hyper183/Original_Hyper_Data_Oracle.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
