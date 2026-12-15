"""Pin Hyper's own original title/menu/settings bridge without changing its game."""
import hashlib,json,struct
from pathlib import Path
from verified_module import ROOT,load_module

def main():
 sha=lambda b:hashlib.sha256(b).hexdigest();_,module=load_module(544);program=(ROOT/'cache/anthology/recovered_ro9/program.bin').read_bytes()
 assert sha(module)=='4ae0a7353287d5bdc3cbf915b6ef50765a66dcdeb18dce4ef0582dbc58ef9f43'
 assert sha(program)=='e1a91fadc8214068c938e92673e1c74966fe0fc51bf6d1324535baeeb6bf22d9'
 pins={0x9a6:'3b41051a',0x9c2:'3b41091a',0x9b9c:'41f900214ab0',0x9bce:'41f9005accc0',0x9bd4:'6100b2d0',
       0x9bde:'4eb900000804',0x9be4:'70016100',
       0x19fc:'429542ad000442ad000842ad000c42ad001042ad0014',
       0x1a16:'41f9002526e0',0x993a:'6100813a',
       0x1a76:'1b7c00010099',0x1a84:'6100f78c1b7c000100ba6004422d00ba',
       0x1212:'082d0007c3774e75',0x1b26:'4e75082d',0x282e:'4e756100'}
 for at,raw in pins.items():assert program[at:at+len(raw)//2].hex()==raw,hex(at)
 # File offsets here are not virtual addresses: virtual = file +1F0000.
 controller_pins={0x23eb0:0x30630100,0x23eb4:0x10600007,0x23ec4:0x24038000,
                  0x23ec8:0x00832025,0x23ed0:0xa4640000,
                  0x3160d8:0x30430080,0x3160f4:0x3042007f,
                  0x31611c:0xa0430000,0x316134:0xa0400000,
                  0x316140:0x80420063,0x31614c:0x30430001,
                  0x316178:0x24028000,0x31617c:0x00621025}
 for off,word in controller_pins.items():assert struct.unpack_from('<I',module,off)[0]==word,hex(off)

 assert struct.unpack_from('<3I',module,0x25270c-0x1f0000)==(0x3c020022,0x24428c30,0x0040f809)
 readers=[]
 for n in range(17):
  source=0x219140+n*0x30;native=0x1b28+n*8;byte,bit=divmod(n,6);disp=(0xc3ba+byte)^1
  assert program[native:native+8]==struct.pack('>4H',0x082d,bit,disp,0x4e75),hex(native)
  readers.append({'source':f'{source:X}','native':f'{native:X}','native_byte':f'{(0xff8000+disp-65536):X}','mask':1<<bit})
 original=module[0x6454e0-0x1f0000:0x656ce0-0x1f0000]
 assert bytes(v for n in range(0,len(original),2)for v in original[n:n+2][::-1])==program[0x12b3a0:0x13cba0]
 report={'module':544,'module_sha256':sha(module),'program_sha256':sha(program),
  'program_pins':{f'{p:X}':v for p,v in pins.items()},'controller_source_file_pins':{f'{p:X}':f'{v:08X}'for p,v in controller_pins.items()},'controller_source_virtual_base':'1F0000','controller_transport':{'source_engine_Select_bit':'0100','native_controller_word_bit':'8000','native_get_controller_stores':['9A6','9C2'],'roulette_byte_source_file':['31611C','316134'],'Start_separate_source_file':['316140','316178'],'host_Select_logical_bit':'0800','host_Start_logical_bit':'0400','other_word_bits_unchanged':True,'original_guest_program_opcodes_changed':False},'OPTION_task_pointer':'214AB0',
  'OPTION_handoff':'9BD4','park_in_existing_native_exit_wait':'9BDE','wait_exit_check':'9BE4',
  'original_exit_clear':'19FC','next_task':'1A16','native_menu_continuation':'993A',
  'continuation_source':'252714 JALR original218C30, matching independent native conversion row00993A',
  'settings_entry':'1A76','settings_completion':'1B26','versus_completion':'282E',
  'secondary_native_reader':'1212','extra_readers':readers,'source_palette':['6454E0','656CE0'],
  'native_palette':['12B3A0','13CBA0'],'palette_bytes':len(original),
  'native_alternate_OPTION_pointer':'5ACCC0','alternate_purpose_reference':'Original STAFF credits; retained ETATS-HYPER.md section2.1 and A-PERSOS-CACHES.md, not Color Edit',
  'alternate_native_runtime_reverified_here':False,'normal_menu_hook_must_not_intercept_alternate_pointer':True,
  'rejected_leads':['254A80 is Game Option DEFAULT helper, not Exit successor','9640 is another original initialization call, not the matching menu continuation','5ACCC0 Color Edit hypothesis rejected; STAFF credits'],
  'source_only':True,'native_runtime_accepted':False,'script_sha256':sha(Path(__file__).read_bytes())}
 out=ROOT/'evidence/hyper183/Native_Hook_Source_Audit.json';out.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
