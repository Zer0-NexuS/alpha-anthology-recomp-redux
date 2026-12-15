"""Pin Gem's own menu/service native bridge to original words and actual bytes."""
import hashlib,json,struct
from pathlib import Path
from verified_module import ROOT,load_module
def main():
    sha=lambda b:hashlib.sha256(b).hexdigest();_,module=load_module(536);program=(ROOT/'cache/anthology/recovered_ro7/program.bin').read_bytes()
    assert sha(module)=='4948432b449ebc01244a59a5ff3f443577426577a5f4baacd4cc86ba8f90b984'
    assert sha(program)=='b57c3bfbec052d50aacfa6d21953b5f414ed01c713da16a92965d31f76e32255'
    pins={0x1c210:'41f90041a180',0x1c216:'4eb900003704',0x1c21c:'4ef90000378a',
          0x1c222:'4eb900000800',0x1c228:'70014eb90000386e60f6',
          0x58d36:'429542ad000442ad000842ad000c42ad001042ad0014',
          0x58d50:'41f9002c27d04eb9000037044ef90000378a',
          0x1bed6:'4eb900058df4',0x58df4:'1b7c00010119',0x58e4e:'4e756000',
          0x1c192:'4eb90005a080',0x5a0ac:'4e75102e'}
    for at,text in pins.items():assert program[at:at+len(text)//2].hex()==text,hex(at)
    source={0x2c37d0:0x3c030042,0x2c37d4:0x2463a180,0x2c37e0:0x3c020023,0x2c37e4:0x244281f0,
            0x2c37f0:0x3c020023,0x2c37f4:0x244283c0,0x2c382c:0x3c020023,0x2c3830:0x24428640,
            0x41f0b4:0x3c03002c,0x41f0b8:0x246327d0,0x41f0c4:0x0c08a07c,0x41f0cc:0x0c08a0f0,
            0x2c2804:0x0040f809,0x2c3524:0x0040f809}
    for at,word in source.items():assert struct.unpack_from('<I',module,at-0x1f0000)[0]==word,hex(at)
    title_tasks=struct.unpack_from('<9I',module,0x42f060-0x1f0000);assert title_tasks[5]==0x2c3790
    readers=[]
    for n in range(21):
        native=0x58e5a+n*8;disp=(0xd48f+n//7)^1
        assert program[native:native+8]==struct.pack('>4H',0x082d,n%7,disp,0x4e75)
        readers.append({'source':f'{0x41fac0+n*0x30:X}','native':f'{native:X}','native_byte':f'{0xff8000+disp-65536:X}','mask':1<<(n%7)})
    colors=module[0x541540-0x1f0000:0x541540-0x1f0000+7680]
    assert bytes(v for n in range(0,len(colors),2)for v in colors[n:n+2][::-1])==program[0x172680:0x174480]
    proof={'source_only':True,'runtime_accepted':False,'module':536,'module_sha256':sha(module),'program_sha256':sha(program),
           'program_pins':{f'{p:X}':v for p,v in pins.items()},'source_pins':{f'{p:X}':f'{v:08X}'for p,v in source.items()},
           'OPTION_cursor':5,'title_cursor_native':'FF5331','OPTION_source_callback':'2C3790','original_menu_task':'41A180',
           'handoff':'1C216','bridge_parking':'1C228','parking_behavior':'Own original MOVEQ1/JSR386E/BRA1C228 field-yield loop. Deliberately use its loop body as the native host bridge; skip the adjacent resident-return request at1C222. This is an adapter decision, not proof that the original PS2 used this parking route.',
           'exit_clear':'58D36','next_task_source':'2C27D0','next_task_native':'1BED6','next_task_bridge':'58D50',
           'settings_entry':'58DF4','settings_completion':'58E4E','versus_completion':'5A0AC','extra_readers':readers,
           'native_palette':'172680','palette_source':'541540','palette_bytes':7680,'palette_mutable_spans':[[n*640,30]for n in range(12)],
           'actual_native_operands_verified':True,'carte_comments_not_authoritative_for_helper_operands':True,
           'script_sha256':sha(Path(__file__).read_bytes())}
    out=ROOT/'evidence/gemfighter184/Native_Hook_Source_Audit.json';out.write_text(json.dumps(proof,indent=2)+'\n');print(json.dumps(proof,indent=2))
if __name__=='__main__':main()
