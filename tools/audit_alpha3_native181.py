"""Source-only audit of Alpha3 e253's original OPTION; no runtime acceptance."""
import hashlib,json,struct,sys,unicodedata
from pathlib import Path
from verified_module import ROOT,load_module
import generate_original_options157 as compiler
sys.path.insert(0,str(ROOT/'third_party/hsfa/src/hsfa'))
import mips
BASE=0x1f0000
LO,HI=0x573e20-BASE,0x57a3f0-BASE
SCHEDULER={0x21f710:'create_task',0x21f8e0:'finish_task',0x21fb60:'yield_field'}
CALLBACK_TABLE=0x58bba0
SOURCE_SHA='73eb766c1107d2d830829cda2c2464cd767d3df25ccd5c9d219872a986c9cb7c'

def main():
    source,data=load_module(253);sha=lambda b:hashlib.sha256(b).hexdigest()
    assert sha(data)==SOURCE_SHA and len(data)==0x69c700
    header=struct.unpack_from('<8I',data)
    assert header==(0x336f574d,4,BASE,0x393c40,0x308a80,0xa80,0x88c700,0x88c700)
    # This header's text/data lengths exclude its64-byte header. Checking
    # word3 as an absolute file end would truncate the last function.
    text_end=0x40+header[3]
    assert text_end+header[4]==len(data) and BASE+len(data)==header[6]
    assert struct.unpack_from('<4I',data,0x583c44-BASE)==(0xdfbf0000,0x27bd0030,0x03e00008,0)
    assert struct.unpack_from('<I',data,text_end)[0]==1
    ins=lambda at:mips.Ins(at,struct.unpack_from('<I',data,at)[0])
    pin={0x238be0:0x3c030057,0x238be4:0x24633e20,0x238bf4:0x2442f710,
         0x573e2c:0x34438000,0x573e38:0x3c030089,0x573e3c:0x2463d0f0,
         0x579388:0x24637dd0,0x579394:0x0c087dc4,0x57939c:0x0c087e38,
         0x574e90:0x24020003,0x574e94:0x0062001a}
    for at,word in pin.items():assert ins(at-BASE).w==word,hex(at)
    callback_words=list(struct.unpack_from('<32I',data,CALLBACK_TABLE-BASE))
    callbacks=sorted(set(callback_words)-{0})
    assert all(BASE+0x80<=p<BASE+text_end for p in callbacks)
    calls={};unsupported={}
    def check(at):
        x=ins(at)
        try:compiler.emit_branch(x,ins(at+4))if compiler.control(x)else compiler.scalar(x)
        except ValueError as error:unsupported[at]={'address':f'{BASE+at:X}','word':f'{x.w:08X}','instruction':str(x),'error':str(error)}
        if x.op in(2,3)and not LO<=x.tgt-BASE<HI:calls.setdefault(x.tgt,set()).add(BASE+at)
        return x
    for at in range(LO,HI,4):check(at)
    todo=[p-BASE for p in set(calls)|set(callbacks)if BASE+0x80<=p<BASE+text_end and p not in SCHEDULER];seen=set()
    while todo:
        at=todo.pop()
        if at in seen or LO<=at<HI or not 0x80<=at<text_end:continue
        assert len(seen)<50000,'Alpha3 original helper graph exceeded bound'
        x=check(at);seen.add(at)
        if x.op in(2,3):
            seen.add(at+4)
            if x.tgt not in SCHEDULER:todo.append(x.tgt-BASE)
            if x.op==3:todo.append(at+8)
        elif x.op==0 and x.fn in(8,9):
            seen.add(at+4)
            if x.fn==9:todo.append(at+8)
        elif x.op in(1,4,5,6,7):seen.add(at+4);todo.extend((at+4+x.simm*4,at+8))
        else:todo.append(at+4)
    for at in sorted(seen):check(at)
    assert set(unsupported)=={0x574e94-BASE},unsupported
    lists=0x59dc60;root=struct.unpack_from('<I',data,lists-BASE+4)[0];assert root==0x59c3d0
    def row(at):
        item,flags,x,y,p=struct.unpack_from('<HHhhI',data,at-BASE);start=p-BASE
        return {'descriptor':f'{at:X}','index':item,'flags':flags,'x':x,'y':y,'label':unicodedata.normalize('NFKC',data[start:data.index(0,start)].decode('shift_jis'))}
    rows=[row(root+n*12)for n in range(6)]
    assert [r['label']for r in rows]==['GAME OPTION','CONTROLLER SETTINGS','SOUND OPTION','DISPLAY ADJUST','SAVE/LOAD','EXIT']
    hidden=[]
    for n,label in [(39,'SECRET OPTION'),(41,'EXTRA OPTION (1)'),(129,'COLOR EDIT')]:
        r=row(struct.unpack_from('<I',data,lists-BASE+n*4)[0]);assert r['label']==label;hidden.append(dict(r,list_index=n))
    flags=[]
    for n in range(17):
        at=0x57a3f0+n*0x30;w=struct.unpack_from('<10I',data,at-BASE)
        byte=n//6;bit=n%6
        assert w[:2]==(0x3c027000,0x8c421114)and w[2]==0x8042c1a5+byte and w[5]==0x30420000|1<<bit
        flags.append({'source':f'{at:X}','source_displacement':f'{0xc1a5+byte:04X}','mask':1<<bit})
    adapters={0x5740e0:0x24100005,0x5740e4:0x2a020006,0x574168:0x24020005,0x57418c:0x2c410006,0x574198:0x3c030089,0x57419c:0x2463c580}
    for at,word in adapters.items():assert ins(at-BASE).w==word
    record={'source_only':True,'runtime_wiring':False,'menu_compiled_or_executed':False,'module':253,'source_bytes':len(data),'source_sha256':SOURCE_SHA,'script_sha256':sha(Path(__file__).read_bytes()),'header_words':[f'{x:X}'for x in header],'text_end_file':f'{text_end:X}','text_end_runtime':f'{BASE+text_end:X}','text_boundary_verified_by_header_sum_and_original_return':True,'native_mode5':'238BA0','native_root':'573E20','native_code_span':['573E20','57A3F0'],'main_instruction_count':(HI-LO)//4,'helper_instruction_count':len(seen),'sprite_table':f'{CALLBACK_TABLE:X}','sprite_table_words':[f'{x:X}'for x in callback_words],'sprite_callbacks':[f'{x:X}'for x in callbacks],'scheduler':{f'{k:X}':v for k,v in SCHEDULER.items()},'next_task':'237DD0','state_pointer':'88D0E8','state_at':'88D0F0','native_RAM_base':'908000','input_displacement':'-4000','graphics_ready':'908095','list_table':f'{lists:X}','original_root_rows':rows,'hidden_pages':hidden,'root_routes_at':'88C580','root_routes':[f'{x:X}'for x in struct.unpack_from('<6I',data,0x88c580-BASE)],'all_access_adapter_sites':{f'{k:X}':f'{v:08X}'for k,v in adapters.items()},'own_DIV_site':'574E94','DIV_original_constant':3,'source_Extra_navigation_pages':3,'four_Extra_labels_not_proof_of_four_active_pages':True,'original_extra_readers':flags,'active_extra_bits':[6,6,5],'controller_profile_defaults_source_argument':2,'controller_layout_and_vectors_pending':True,'record_existing_contract_lead':'174 rows/2784bytes;source export57A290..57A3F0;reverify before wiring','palette_source_lead':'641230;own import in579D..57A28C;layout/stride/identity pending','sound_command_lead':'281E50','sound_stop_lead':'282090','unsupported_shared_emitter_instructions':list(unsupported.values()),'shared_emitter_sha256':sha(Path(compiler.__file__).read_bytes()),'external_services':{f'{k:X}':[f'{x:X}'for x in sorted(v)]for k,v in sorted(calls.items())if k-BASE not in seen},'next':'Trace sprite actor/palette/packet layout, physical controller source, own settings/records/palette contracts; emit fingerprinted own DIV and static tasks without changing shared emitter; compile/component verify before production integration.'}
    out=ROOT/'evidence/alpha3181';out.mkdir(exist_ok=True)
    (out/'Original_Native_Menu_Source_Audit.json').write_text(json.dumps(record,indent=2)+'\n')
    print(json.dumps({k:v for k,v in record.items()if k not in ['external_services','sprite_table_words','original_root_rows','hidden_pages','original_extra_readers']},indent=2))
if __name__=='__main__':main()
