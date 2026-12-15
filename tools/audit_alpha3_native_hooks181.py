"""Bind Alpha3 native menu/service bridge candidates to original source bytes.

This is a source audit. Natural title entry/exit and actual runtime acceptance
must follow; source addresses alone do not establish those results.
"""
import hashlib,json,struct
from pathlib import Path
from verified_module import ROOT,load_module

def main():
    sha=lambda b:hashlib.sha256(b).hexdigest()
    _,module=load_module(253);program=(ROOT/'cache/anthology/recovered_ro3/program.bin').read_bytes()
    assert sha(module)=='73eb766c1107d2d830829cda2c2464cd767d3df25ccd5c9d219872a986c9cb7c'
    assert sha(program)=='31181f6a6b8ca1fef3c6117113511dd3de42c31818d2942994ebbd7bb44c5598'
    pins={0x6fc6:'41f900573e20',0x6fcc:'6100c120',0x6fd8:'70016100',
          0x91d6a:'429542ad000442ad000842ad000c42ad001042ad0014',
          0x91d84:'41f900237dd0',0x6cb6:'4eb900091e28',
          0x91e28:'1b7c0001',0x91e3a:'6100efce1b7c000100ba6004422d00ba',0x91eb4:'4e756000',0x92e2c:'4e75422d'}
    for at,text in pins.items():assert program[at:at+len(text)//2].hex()==text,hex(at)
    source_pins={0x238be0:0x3c030057,0x238be4:0x24633e20,0x238bf4:0x2442f710,
                 0x579384:0x3c030023,0x579388:0x24637dd0,
                 0x237de8:0x3c020058,0x237dec:0x24429990,
                 0x579a9c:0x2464c172,0x579ac4:0x2484c1a5}
    for at,word in source_pins.items():assert struct.unpack_from('<I',module,at-0x1f0000)[0]==word,hex(at)
    flags=[]
    for reader in range(17):
        source=0x57a3f0+reader*0x30;native=0x91ec4+reader*8
        byte,bit=divmod(reader,6);displacement=(0xc1a5+byte)^1
        expected=struct.pack('>4H',0x082d,bit,displacement,0x4e75)
        assert program[native:native+8]==expected,hex(native)
        flags.append({'source':f'{source:X}','native':f'{native:X}','native_byte':f'{0xff0000+(displacement-0x8000):X}','mask':1<<bit})
    proof={'source_only':True,'runtime_accepted':False,'source_module':253,'module_sha256':sha(module),'program_sha256':sha(program),
           'program_pins':{f'{k:X}':v for k,v in pins.items()},'source_pins':{f'{k:X}':f'{v:08X}'for k,v in source_pins.items()},
           'original_OPTION_callback':'6FB2','original_native_menu_task_pointer':'573E20','menu_handoff_candidate':'6FCC',
           'native_wait_loop':'6FD4','wait_exit_candidate':'6FD8','original_exit_clear_sequence':'91D6A',
           'original_next_task_source':'237DD0','original_next_task_native_equivalent':'6CB6','next_task_dispatch_candidate':'91D84',
           'settings_import_candidate':'91E28','records_ready_candidate':'91EB4','versus_copy_done_candidate':'92E2C',
           'settings_import_completion_boundary':'91EB4',
           'recovered_wrapper_default_only_secondary_requires_original_completion_transfer':True,
           'Extra_readers':flags,'native_operands_already_match_original_source_byte_lanes':True,
           'source_palette':'641230','native_palette':'1515F0','palette_bytes':26944,'palette_offset_header_bytes':64,
           'note':'Use actual original callback creation and original exit clear/next-task flow. Do not force the title cursor or claim controller entry from this source audit.',
           'script_sha256':sha(Path(__file__).read_bytes())}
    (ROOT/'evidence/alpha3181/Native_Hook_Source_Audit.json').write_text(json.dumps(proof,indent=2)+'\n');print(json.dumps(proof,indent=2))
if __name__=='__main__':main()
