"""Independent bounded original-source palette vectors, including its skip gate."""
import hashlib,json,struct
from pathlib import Path
from verified_module import ROOT,load_module
from verify_training_dispatch import TrainingKernel,MASK

def main():
 _,module=load_module(544);_,resident=load_module(203)
 original=module[0x6454e0-0x1f0000:0x656ce0-0x1f0000]
 native=(ROOT/'cache/anthology/recovered_ro9/program.bin').read_bytes()
 swapped=lambda b:bytes(v for n in range(0,len(b),2)for v in b[n:n+2][::-1])
 assert len(original)==71680 and swapped(original)==native[0x12b3a0:0x13cba0]
 assert hashlib.sha256(original).hexdigest()=='5d523f51d66c0686b96054e604a2a97c2aff0833a50bd2f24bae3a6956ad1219'
 assert struct.unpack_from('<2I',module,0x218ed4-0x1f0000)==(0x0c046272,0)
 assert struct.unpack_from('<I',module,0x218edc-0x1f0000)[0]==0x14400090
 savedAt=0x2000000;output=bytearray(b'HYPRCOL1'+struct.pack('<I',8));rows=[]
 for seed in range(8):
  image=bytearray(resident[0xd010:0x10010])
  for offset,chars in [(0x2000,13),(0x2480,30),(0x2840,36)]:
   for n in range(chars*16):struct.pack_into('<H',image,offset+n*2,(seed*173+n*29+offset)&0xfff)
  if seed&1:image[0x1fcc:0x1fdc]=module[0x5af560-0x1f0000:0x5af570-0x1f0000]
  k=TrainingKernel(module);k.store(0x19e438,savedAt,4)
  for n,v in enumerate(image):k.store(savedAt+n,v,1)
  pc=0x218ebc;steps=0;calls=0
  while pc!=0x219120:
   steps+=1;assert steps<100000 and 0x218ebc<=pc<0x219120,(hex(pc),steps)
   control=k.execute(pc)
   if control is None:pc+=4;continue
   assert k.execute(pc+4)is None
   kind,target=control
   if kind=='call':
    assert target==0x1189c8 and k.r[6]==16
    a,b=k.r[4],k.r[5];left=bytes(k.load(a+i,1)for i in range(16));right=bytes(k.load(b+i,1)for i in range(16))
    k.r[2]=(0 if left==right else -1)&MASK;pc+=8;calls+=1
   else:assert kind=='branch';pc=target
  assert calls==1
  expected=bytes(k.load(0x6454e0+n,1)for n in range(71680));changed=sum(a!=b for a,b in zip(original,expected))
  assert bool(changed)==bool(seed&1)
  output+=image+swapped(expected);rows.append({'seed':seed,'prerequisite_matches':bool(seed&1),'changed_source_bytes':changed,'original_instructions':steps,'saved_image_unchanged':True})
  assert bytes(k.load(savedAt+n,1)for n in range(0x3000))==image
 dest=ROOT/'cache/tests/hyper_palette_vectors183.bin';dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(output)
 report={'source_module':544,'cases':8,'gate_source':['218EBC','218EDC'],'saved_gate_offset':'1FCC','source_gate':'5AF560','gate_bytes':16,'gate_meaning_uninferred':True,'palette_source':['6454E0','656CE0'],'native_span':['12B3A0','13CBA0'],'palette_bytes':71680,'source_span_sha256':hashlib.sha256(original).hexdigest(),'native_word_swap_exact':True,'original_loops':[13,30,36],'vector_sha256':hashlib.sha256(output).hexdigest(),'vector_bytes':len(output),'rows':rows,'generator_sha256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'offline_source_execution_only':True,'production_runtime_interpreter':False}
 path=ROOT/'evidence/hyper183/Original_Palette_Oracle.json';path.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
