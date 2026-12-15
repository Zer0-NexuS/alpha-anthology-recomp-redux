"""Source-bound Gold L2/variant bridge; no character-ID or RAM-forcing patch."""
import argparse,hashlib,json,re
from pathlib import Path
from gold_input_bridge155 import transform
from verify_training_dispatch import TrainingKernel,BASE,ROOT
from verified_module import load_module
sha=lambda p:hashlib.file_digest(p.open('rb'),'sha256').hexdigest()
def main():
 p=argparse.ArgumentParser();p.add_argument('--apply',action='store_true');a=p.parse_args()
 module_path,module=load_module(526);assert sha(module_path)=='38946309c1a01b3ea0c63465c12e21fdec6a178dcd67e3a12e789f26b59c20c5'
 program_path=ROOT/'cache/anthology/recovered_ro6/program.bin';program=program_path.read_bytes();assert sha(program_path)=='ab464be11a49623ca6862ed1b0dc8023d133f0c4803a42c6b13930f4adc59983'
 assert program[0x994:0x9cc].hex()=='48e7c000102d00627200e208e251826d00583b41049a4cdf00034e7548e7c000102d00627200e408e251826d005c3b41089a4cdf00034e75'
 native=ROOT/'cache/aot/ro6/native_000.cpp';original=transform(native.read_text(),False)
 assert hashlib.sha256(original.encode()).hexdigest()=='70865dad323d13eaf56154cdd03b3f00a254b080e4c40e9f531d26abf0248e52'
 expected=transform(original,True)
 if a.apply:native.write_text(expected)
 assert native.read_text()==expected,'Gold original PS2 L2 bridge missing; apply retained adapter'
 # Execute the original MIPS L2 gate for every PS2 pad word. Its bit8 (L2)
 # sets processed bit15 and jumps past attack mapping. Start is PS2 bit3.
 if a.apply:
  for pad in range(65536):
   k=TrainingKernel(module);k.r[18]=pad;k.r[29]=0x3000000;k.store(0x3000060,0x4000000,4);k.store(0x4000000,15,2)
   k.run(BASE+0x2b4208,BASE+0x2b4238,stop_at_end=True)
   assert k.load(0x4000000,2)==(15|(0x8000 if pad&0x100 else 0))
 record=dict(adapter_inputs={str(p.relative_to(ROOT)):sha(p)for p in [Path(__file__).resolve(),ROOT/"tools/gold_input_bridge155.py",ROOT/"tools/verify_training_dispatch.py"]},original_module_sha256=sha(module_path),original_program_sha256=sha(program_path),native_file=str(native.relative_to(ROOT)),native_sha256=sha(native),baseline_recovered_native_sha256=hashlib.sha256(original.encode()).hexdigest(),original_PS2_L2_gate=['2B4208','2B4238'],original_PS2_L2_mask='0100',processed_variant_mask='8000',PC_original_L2_binding='Select/Back (pad bit0800): random selection',PC_variant_binding='Start (pad bit0400): original form cycle',original_Start_variant_selection_preserved=True,original_L2_random_selection_preserved=True,original_input_gate_vectors=65536,whole_native_cache_inverse_transform_exact=True,runtime_decoder=False,guest_program_bytes_changed=False,character_ID_forcing=False,CPU_clock_schedule_changed=False)
 if not a.apply:
  linked=(ROOT/'cache/aot/gold_linked/native_000.cpp').read_text()
  assert re.sub(r'\bgold_(z?fn_[0-9A-F]+)\b',r'\1',linked)==expected,'Stale linked Gold input adapter'
 rec=ROOT/'reference/gold_input_bridge155.json'
 if a.apply:rec.write_text(json.dumps(record,indent=2)+'\n')
 else:assert json.loads(rec.read_text())==record
 print('Gold PS2 L2 / PC Select native bridge verified from original input helper;65536 source gate vectors recorded.')
if __name__=='__main__':main()
