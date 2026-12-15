"""Read-only source audit of Alpha2's original native OPTION task and services."""
import hashlib
import json
from pathlib import Path
import struct
import sys
import unicodedata

from verified_module import ROOT, load_module
import generate_original_options157 as compiler

sys.path.insert(0, str(ROOT/'third_party/hsfa/src/hsfa'))
import mips

BASE=0x1f0000
LO,HI=0x2dcf20,0x2e28b0
SCHEDULER={0x233d70:'create_task',0x233f40:'finish_task',0x2341c0:'yield_field'}

def main():
    source,data=load_module(543)
    digest=hashlib.sha256(data).hexdigest()
    assert digest=='e89c078ac6da0f7483ef4928573996a51fc0f08be140bd802b4542590dc798aa'
    code_end=struct.unpack_from('<I',data,12)[0]
    instruction=lambda at:mips.Ins(at,struct.unpack_from('<I',data,at)[0])
    calls={};unsupported=[]
    def check(at):
        x=instruction(at)
        try:
            compiler.emit_branch(x,instruction(at+4))if compiler.control(x)else compiler.scalar(x)
        except ValueError as error:unsupported.append({'address':f'{BASE+at:X}','instruction':str(x),'error':str(error)})
        if x.op in (2,3) and not LO<=x.tgt-BASE<HI:
            calls.setdefault(x.tgt,[]).append(BASE+at)
        return x
    for at in range(LO,HI,4):check(at)
    # Original4B95DC/E0uses signed ADDIU E400: table4EE400.
    # Gold's analogous table is4ECE00 and must not be reused by address.
    assert struct.unpack_from('<2I',data,0x4b95dc-BASE)==(0x3c02004f,0x2442e400)
    sprite_callbacks=list(struct.unpack_from('<15I',data,0x4ee400-BASE))
    assert sprite_callbacks==[0x4b9610,0x4b9bd0,0x4ba280,0x4ba930,0x4bb3d0,
                             0x4bbe80,0x4bbe90,0x4bc280,0x4bc680,0x4bca30,
                             0x4bd260,0x4bda90,0x4bde40,0x4be2e0,0x4be7d0]
    todo=[target-BASE for target in calls if BASE+0x80<=target<BASE+code_end and target not in SCHEDULER]
    todo.extend(target-BASE for target in sprite_callbacks)
    helpers=set()
    while todo:
        at=todo.pop()
        if at in helpers or LO<=at<HI or not 0x80<=at<code_end:continue
        assert len(helpers)<100000,'Unbounded original helper graph'
        x=check(at);helpers.add(at)
        if x.op in (2,3):
            helpers.add(at+4)
            if x.tgt not in SCHEDULER:todo.append(x.tgt-BASE)
            if x.op==3:todo.append(at+8)
        elif x.op==0 and x.fn in (8,9):
            helpers.add(at+4)
            if x.fn==9:todo.append(at+8)
        elif x.op in (1,4,5,6,7):
            helpers.add(at+4);todo.extend((at+4+x.simm*4,at+8))
        else:todo.append(at+4)
    root_list=0x4ee740;lists=0x4efe80
    assert struct.unpack_from('<I',data,lists-BASE+4)[0]==root_list
    def label(pointer):
        at=pointer-BASE;end=data.index(0,at)
        return unicodedata.normalize('NFKC',data[at:end].decode('shift_jis'))
    rows=[]
    for row in range(6):
        at=root_list-BASE+row*12
        item,flags,x,y,pointer=struct.unpack_from('<HHhhI',data,at)
        rows.append({'index':item,'flags':flags,'x':x,'y':y,'label':label(pointer),'descriptor':f'{at+BASE:X}'})
    extra=[]
    for descriptor in (0x4eed70,0x4eee48,0x4efb08):
        indexes=[n for n in range(160)if struct.unpack_from('<I',data,lists-BASE+n*4)[0]==descriptor]
        pointer=struct.unpack_from('<I',data,descriptor-BASE+8)[0]
        extra.append({'descriptor':f'{descriptor:X}','list_indexes':indexes,'label':label(pointer)})
    adapter=[]
    for at,word in [(0x4cd1e0,0x24100005),(0x4cd1e4,0x2a020006),
                    (0x4cd268,0x24020005),(0x4cd28c,0x2c410006),
                    (0x4cd298,0x3c030077),(0x4cd29c,0x24634be0)]:
        assert struct.unpack_from('<I',data,at-BASE)[0]==word
        adapter.append({'address':f'{at:X}','word':f'{word:08X}','instruction':str(instruction(at-BASE))})
    routes=list(struct.unpack_from('<6I',data,0x774be0-BASE))
    external={target:sites for target,sites in calls.items()if target-BASE not in helpers}
    controller_sites=[]
    for call in external[0x1cd540]:
        assert struct.unpack_from('<I',data,call-BASE-8)[0]==0x24040007
        controller_sites.append(f'{call:X}')
    palette_lookup=list(data[0x4ee630-BASE:0x4ee630-BASE+23])
    assert palette_lookup==list(range(19))+list(range(20,24))
    assert struct.unpack_from('<I',data,0x4d2740-BASE)[0]==0x2aa30017
    record={'source_module':543,'source_sha256':digest,'source_bytes':len(data),
            'source_script_sha256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
            'root_task':'4CCF20','native_code_span':['4CCF20','4D28B0'],
            'main_instruction_count':(HI-LO)//4,'direct_helper_instruction_count':len(helpers),
            'original_sprite_callbacks':{'table':'4EE400','dispatcher':'4B95DC..4B95EC',
                                         'targets':[f'{target:X}'for target in sprite_callbacks]},
            'unsupported_static_instructions':unsupported,
            'scheduler':{f'{address:X}':name for address,name in SCHEDULER.items()},
            'state_pointer':'775700','state_bytes':'775710','shared_native_RAM_base':'808000',
            'original_root_rows':rows,'list_table':f'{lists:X}','additional_native_pages':extra,
            'original_root_routes':[f'{x:X}'for x in routes],
            'controller_profile':7,'controller_assignments':'80..8F',
            'controller_vibration':'AE/AF','controller_rapid':'C0/C1',
            'controller_default_call_sites':controller_sites,
            'all_access_adapter_sites':adapter,'all_access_runtime_implemented':False,
            'external_services':{f'{target:X}':[f'{at:X}'for at in sites]for target,sites in sorted(external.items())},
            'own_saved_scalars':'1E8C','own_saved_extra_flags':'1E96 (3bytes,15original flags)',
            'own_saved_records':{'groups':['1EBC+80','1F0C+80','1F5C+64'],'tail':'1E9A','bytes':225},
            'own_color_import':{'loop':['4D2624','4D274C'],'saved_color_base':'21A0',
                                'source_palette_base':'631000','native_palette_bytes':24*960,
                                'source_character_lookup':'4EE630','source_character_ids':palette_lookup,
                                'special_character17_duplicate_into19':'saved23C0 -> source635740',
                                'indirect_actor_callbacks_bound_by_source':True},
            'prior_data_vectors':'evidence/alpha2156/Native_Option_Source_Audit.json',
            'player_native_menu_wiring':False,'runtime_instruction_decoder':False,
            'next':'Compile this source graph and its bounded indirect sprite callbacks; share verified platform services through title-specific addresses. Native title route/storage/cold tests remain pending.'}
    out=ROOT/'evidence/alpha2172';out.mkdir(exist_ok=True)
    (out/'Original_Native_Menu_Source_Audit.json').write_text(json.dumps(record,indent=2)+'\n')
    print(json.dumps({key:value for key,value in record.items()if key not in ['external_services','source_script_sha256']},indent=2))

if __name__=='__main__':main()
