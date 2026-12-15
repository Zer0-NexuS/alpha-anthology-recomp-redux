"""Generate/check Hyper native code with its own original menu service hooks."""
import argparse,hashlib,json,re,struct,subprocess,sys
from pathlib import Path
from verified_module import ROOT,load_module

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def records(paths):return{p.relative_to(ROOT).as_posix():sha(p)for p in sorted(paths)}
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--check',action='store_true');a=p.parse_args()
 folder=ROOT/'cache/anthology/recovered_ro9';out=ROOT/'cache/aot/ro9';receipt=ROOT/'reference/hyper_native_aot183.json'
 pins={'program.bin':'e1a91fadc8214068c938e92673e1c74966fe0fc51bf6d1324535baeeb6bf22d9','entries_complete.txt':'f99ba8a5dff5761a666d54bb5e8d0ead57886a4922d99d1fdb24347a1685765d','ext_940000.bin':'be48fbf77d79895026a0a5bc55236b38b0987394f130dee9ad67788aed9c75a4','ext_c84000.bin':'214b29fb3045d0a7ea2561127724d595f63e5f4f168f68bc39f86cc49d4decca'}
 for n,s in pins.items():assert sha(folder/n)==s,n
 image=bytearray(b'\xff')*0xd0b188;image[:0x400000]=(folder/'program.bin').read_bytes()
 for base,n in [(0x940000,'ext_940000.bin'),(0xc84000,'ext_c84000.bin')]:data=(folder/n).read_bytes();image[base:base+len(data)]=data
 assert hashlib.sha256(image).hexdigest()=='02ebf4bed17d12f134f1dfc44f552d99b536fb393cb9da5fd490d410d6074d09'
 image_path=folder/'program_aot.bin'
 if not image_path.exists()or image_path.read_bytes()!=image:image_path.write_bytes(image)
 # The original stage dispatcher can enter at this conditional branch.
 # A fall-through translation alone cannot resume an independent entry.
 stage_entries={0x078578:0x6C06}
 for pc,opcode in stage_entries.items():
  assert struct.unpack_from('>H',image,pc)[0]==opcode,hex(pc)
 seeds={int(line,16) for line in (folder/'entries_complete.txt').read_text().splitlines() if line.strip()}
 stage_seed_file=folder/'entries_with_stage_dispatch.txt'
 seed_text=''.join(f'{pc:06x}\n' for pc in sorted(seeds | stage_entries.keys()))
 if not stage_seed_file.exists()or stage_seed_file.read_text()!=seed_text:stage_seed_file.write_text(seed_text)
 hooks=ROOT/'src/hyper_native_hooks183.txt';base=ROOT/'src/wide_ro9_hooks.txt'
 expected={int(x,16)for x in base.read_text().split()}|{0x9a6,0x9c2,0x9bd4,0x9be4,0x1a16,0x1a76,0x1b26,0x282e}
 assert{int(x,16)for x in hooks.read_text().split()}==expected
 subprocess.run([sys.executable,str(ROOT/'tools/audit_hyper_native_hooks183.py')],check=True,stdout=subprocess.DEVNULL)
 module_path,module=load_module(544)
 offsets=[]
 for at,count,add in [(0x5af4f0,13,0),(0x5af500,30,0),(0x5af520,36,320)]:
  for index in module[at-0x1f0000:at-0x1f0000+count]:
   pointer=struct.unpack_from('<I',module,0x6452e0-0x1f0000+index*4)[0]
   offset=pointer+add-0x6454e0;assert 0<=offset<=0x11800-30;offsets.append(offset)
 assert len(set(offsets))==79
 header=ROOT/'src/hyper_palette_contract183.h'
 text='// Generated from original Hyper e544 palette pointers/maps.\n#pragma once\n#include <array>\n#include <cstdint>\nnamespace alpha {\ninline constexpr std::array<uint32_t,79> hyperPaletteOffsets183{'+','.join(hex(x)for x in offsets)+'};\n}\n'
 if a.check:assert header.read_text()==text,'Stale Hyper palette contract'
 else:header.write_text(text)
 inputs=[folder/n for n in pins]+[stage_seed_file,base,hooks,module_path,header,Path(__file__).resolve(),ROOT/'tools/audit_hyper_native_hooks183.py',*list((ROOT/'third_party/cps2recomp/tools').glob('*.py'))];before=records(inputs)
 if not a.check:
  subprocess.run([sys.executable,str(ROOT/'third_party/cps2recomp/tools/recomp.py'),'--program',str(image_path),'--entries',str(stage_seed_file),'--no-tables','--hooks',str(hooks),'--out',str(out)],check=True);assert records(inputs)==before
 outputs=records(list(out.glob('*.cpp'))+list(out.glob('*.h')));assert outputs
 text='\n'.join(p.read_text()for p in out.glob('native_*.cpp'));assert'c.Interpret('not in text
 present={int(x,16)for x in re.findall(r'HOOK\(0x([0-9a-fA-F]+)u\)',text)};assert expected<=present
 dispatch={int(x,16) for x in re.findall(r'\{0x([0-9a-fA-F]+),\s*fn_', (out/'native_table.cpp').read_text())}
 assert stage_entries.keys()<=dispatch,'Missing Hyper stage entry'
 current={'inputs':before,'outputs':outputs,'required_hooks':sorted(expected),'source_program_aot_sha256':hashlib.sha256(image).hexdigest(),'interpreter_fallbacks':0,'palette_mutable_spans':[[n,30]for n in offsets]}
 if a.check:assert json.loads(receipt.read_text())==current,'Stale Hyper native code; regenerate with generate_hyper_native183.py'
 else:receipt.write_text(json.dumps(current,indent=2)+'\n')
 print('Hyper original native menu/service generation verified by content')
if __name__=='__main__':main()
