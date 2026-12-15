"""Read-only audit of Gem Fighter's own region selector and DEFAULT tables."""
from pathlib import Path
import hashlib,json,struct
from verified_module import ROOT,load_module

def main():
    _,module=load_module(536)
    assert hashlib.sha256(module).hexdigest()=='4948432b449ebc01244a59a5ff3f443577426577a5f4baacd4cc86ba8f90b984'
    program=(ROOT/'build/runtime/gemfighter/program.bin').read_bytes()
    assert hashlib.sha256(program).hexdigest()=='b57c3bfbec052d50aacfa6d21953b5f414ed01c713da16a92965d31f76e32255'
    assert program[0x3588:0x358e]==bytes.fromhex('3b7c00020110')
    pins={0x22add8:0x84640110,0x22adf4:0x3c030056,0x22adf8:0x24632ee0,0x22ae00:0x84640000,0x22ae24:0x00832021}
    for at,word in pins.items():assert struct.unpack_from('<I',module,at-0x1f0000)[0]==word,hex(at)
    table=0x562ee0-0x1f0000;rows=[]
    for region in range(0,14,2):
        offset=struct.unpack_from('<h',module,table+region)[0];at=table+offset
        native=list(module[at+16:at+23]);saved=native[:4]+[native[4]-1,native[6]]
        rows.append({'region':region,'table_offset':offset,'native_fields_16_through22':native,'saved_six_values':saved})
    assert rows[1]['saved_six_values']==[4,1,0,4,1,1]
    assert rows[0]['saved_six_values']==[1,1,1,4,1,1]
    proof={'source_module':536,'module_sha256':hashlib.sha256(module).hexdigest(),'program_sha256':hashlib.sha256(program).hexdigest(),'native_region_initialization':{'pc':'003588','bytes':'3B7C00020110','instruction':'MOVE.W #2,$110(A5)','A5':'FF8000','native_region_address':'FF8110'},'menu_region_address':'668110','source_DEFAULT_loader':'22ADD0..22AEFC','source_table':'562EE0','pins':{f'{at:X}':f'{w:08X}'for at,w in pins.items()},'regional_defaults':rows,'USA_region2_matches_resident_factory':True,'finding':'Missing menu region handoff selected region0. Bind only Gem own668110 from nativeFF8110; retain every original table.'}
    (ROOT/'evidence/gemfighter184/Original_Region_Defaults_Audit.json').write_text(json.dumps(proof,indent=2)+'\n');print(json.dumps(proof,indent=2))
if __name__=='__main__':main()
