"""Pin Upper's original native OPTION/settings bridge; source audit only."""
import hashlib,json,struct
from pathlib import Path
from verified_module import ROOT,load_module

def main():
 sha=lambda b:hashlib.sha256(b).hexdigest();_,module=load_module(350);program=(ROOT/'cache/anthology/recovered_ro5/program.bin').read_bytes()
 assert sha(module)=='da459df4a2fe73b4ad12253938ba10b0b1c4e8710a167566cb78423833491c8d'and sha(program)=='87a1a6cc6350ffe19d177678fd7fa533b2f62287f507e4e2f34b93ee218680ee'
 pins={0x73b4:'41f9005f22e0',0x73ba:'6100c0be',0x73c6:'70016100',0x9e50a:'429542ad000442ad000842ad000c42ad001042ad0014',0x9e524:'41f90023d950',0x70a8:'4eb90009e5c8',0x9e5c8:'1b7c0001',0x9e5da:'4eb9000012041b7c000100ba6004422d00ba',0x9e640:'4e756000',0x9f5da:'4e75422d'}
 for at,text in pins.items():assert program[at:at+len(text)//2].hex()==text,hex(at)
 readers=[]
 for n in range(17):
  src=0x5f8020+n*0x30;native=0x9e650+n*8;byte,bit=divmod(n,6);displacement=(0xc3a7+byte)^1;expected=struct.pack('>4H',0x082d,bit,displacement,0x4e75);assert program[native:native+8]==expected,hex(native)
  readers.append({'source':f'{src:X}','native':f'{native:X}','native_byte':f'{0xff0000+(displacement-0x8000):X}','mask':1<<bit})
 source=module[0x6f6b30-0x1f0000:0x6ff280-0x1f0000];assert bytes(v for n in range(0,len(source),2)for v in source[n:n+2][::-1])==program[0x18ce70:0x1955c0]
 proof={'module':350,'module_sha256':sha(module),'program_sha256':sha(program),'program_pins':{f'{k:X}':v for k,v in pins.items()},'OPTION_task_pointer':'5F22E0','OPTION_handoff_candidate':'73BA','original_wait':'73C2','original_exit_candidate':'73C6','original_exit_clear_sequence':'9E50A','next_task_candidate':'9E524','next_task_continuation':'70A8','settings_entry':'9E5C8','settings_completion':'9E640','versus_completion':'9F5DA','extra_readers':readers,'source_palette':'6F6B30','native_palette':'18CE70','palette_bytes':len(source),'source_execution_only':True,'production_native_runtime_accepted':False,'script_sha256':sha(Path(__file__).read_bytes())}
 (ROOT/'evidence/upper182/Native_Hook_Source_Audit.json').write_text(json.dumps(proof,indent=2)+'\n');print(json.dumps(proof,indent=2))
if __name__=='__main__':main()
