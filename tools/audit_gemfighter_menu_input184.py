"""Read-only pins for Gem's own menu input/confirmation and Sound controls."""
import hashlib,json,struct
from pathlib import Path
from verified_module import ROOT,load_module

def main():
    _,b=load_module(536);assert hashlib.sha256(b).hexdigest()=='4948432b449ebc01244a59a5ff3f443577426577a5f4baacd4cc86ba8f90b984'
    def word(at):return struct.unpack_from('<I',b,at-0x1f0000)[0]
    masks={0x41a498:0x1000,0x41a8c0:0x1000,0x41b24c:0x1000,0x41b588:0x1000,0x41ba28:0x1000,0x41c3ec:0x1000,0x41c944:0x1000,0x41d2cc:0x1000,0x41dbbc:0x1000,0x41ecb8:0x1000,0x21dc1c:0x300,0x41cbac:0x200,0x41cc00:0x400}
    for at,value in masks.items():assert word(at)>>26==12 and word(at)&65535==value,hex(at)
    assert word(0x41cbe4)==0xc000000|(0x21ed20>>2)
    assert word(0x41cc0c)==0xc000000|(0x21ef00>>2)
    assert word(0x21dcb4)&65535==0x8000 and word(0x21dd24)&65535==0x8000
    assert word(0x41cb60)&65535==0x89f and word(0x41cb84)&65535==0x8a0
    dates=[]
    for n in range(2):
        at=0x439f50+8*n;data=b[at-0x1f0000:at-0x1f0000+8]
        dates.append({'source':f'{at:X}','eight_secret_bytes':list(data),'sha256':hashlib.sha256(data).hexdigest()})
    proof={'module':536,'source_sha256':hashlib.sha256(b).hexdigest(),'native_fields':{'P1_held':'FF805C','P2_held':'FF8060','P1_edge':'FF5334','P2_edge':'FF5336','P1_repeat':'FF5338','P2_repeat':'FF533A','P1_confirm':'FF5340','P2_confirm':'FF5342','merged_held':'FF5344','merged_edge':'FF5346','merged_repeat':'FF5348','merged_confirm':'FF534A'},'D330_is_title_cursor_alias_not_P1_held':True,'original_opcode_masks':{f'{at:X}':{'word':f'{word(at):08X}','mask':f'{v:04X}'}for at,v in masks.items()},'menu_confirm':'0300 plus rising Start8000','menu_Back':'1000','original_native_Sound_ID_range':'0000..089F inclusive (08A0 choices)','host_Gem_picker_count':'07ED unchanged; original menu raw IDs must not be rejected at the narrower host picker limit','Sound_Play':'edge0200 calls21ED20','Sound_Stop':'edge0400 calls21EF00','raw_menu_opposite_directions':'Actual native sampler preserves03; actor movement normalizer table maps03to02 but is a separate path. Rejected adapter01 applied actor rules to menus.','Secret_dates_copy_eight_bytes_not_raw_mode':dates,'host_direction_repeat':'Existing host30/5 policy retained; all-combination runtime checks cover first edges, not original held-repeat timing.','runtime_proof':'Native_Menu_Input_Observation01 and forthcoming full frontend adapter matrix; this is source evidence, not Windows acceptance.'}
    (ROOT/'evidence/gemfighter184/Original_Menu_Input_Audit.json').write_text(json.dumps(proof,indent=2)+'\n');print(json.dumps({k:v for k,v in proof.items()if k not in ['original_opcode_masks','native_fields']},indent=2))
if __name__=='__main__':main()
