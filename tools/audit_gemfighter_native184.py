"""Pin Gem Fighter's own original native menus; read-only source evidence."""
import collections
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

BASE = 0x1f0000
LO, HI = 0x41a180-BASE, 0x41fa00-BASE
SHA = '4948432b449ebc01244a59a5ff3f443577426577a5f4baacd4cc86ba8f90b984'
SCHEDULER = {0x2281f0: 'create_task', 0x2283c0: 'finish_task', 0x228640: 'yield_field'}
CALLBACK_TABLE=0x42c050
CALLBACKS=[0x248050,0x248590,0x248b80,0x249180,0x249b80,0x24a5c0,0x24a890,0x24ad40,0x24b230]

def fixed_target(ins,x):
    if not(x.op==0 and x.fn in (8,9))or x.va<8:return None
    a,c=ins(x.va-8),ins(x.va-4)
    if a.m!='lui'or c.m not in ('addiu','ori')or not a.rt==c.rs==c.rt==x.rs:return None
    return ((a.imm<<16)+(c.simm if c.m=='addiu'else c.imm))&0xffffffff

def main():
    path, data = load_module(536)
    assert len(data) == 4570880 and hashlib.sha256(data).hexdigest() == SHA
    assert struct.unpack_from('<7I', data) == (0x336f574d,8,BASE,0x239ec0,0x222000,0xa80,0x64bf00)
    end = struct.unpack_from('<I',data,12)[0]+0x40
    ins = lambda at: mips.Ins(at,struct.unpack_from('<I',data,at)[0])
    pins = {0x2c37d0:0x3c030042,0x2c37d4:0x2463a180,0x2c37dc:0xac431100,
            0x2c37e0:0x3c020023,0x2c37e4:0x244281f0,0x2c37f4:0x244283c0,
            0x41a188:0x3c020066,0x41a18c:0x34438000,
            0x41a198:0x3c030065,0x41a19c:0x2463c8d0,
            0x41a440:0x24100005,0x41a444:0x2a020006,
            0x41a4c8:0x24020005,0x41a4ec:0x2c410006,
            0x41a4f8:0x3c030065,0x41a4fc:0x2463bd20,
            0x41f13c:0x3c020044,0x41f140:0x2442b660}
    for address,word in pins.items():
        assert ins(address-BASE).w == word, hex(address)
    # ADDIU sign-extends its low half. LUI23/ADDIU81F0 means2281F0.
    assert (0x230000+ins(0x2c37e4-BASE).simm)==0x2281f0
    assert (0x230000+ins(0x2c37f4-BASE).simm)==0x2283c0
    assert ins(0x41a234-BASE).tgt==0x228640
    assert struct.unpack_from('<2I',data,0x248014-BASE)==(0x3c020043,0x2442c050)
    assert struct.unpack_from('<12I',data,CALLBACK_TABLE-BASE)==tuple(CALLBACKS+[0,0,0])
    assert ins(0x41e210-BASE).w==0xa0430115
    for at in [0x22f67c,0x22f77c]:assert ins(at-BASE).w==0x24428640
    inputs=[(0x41a734,20),(0x41a3fc,24),(0x41a4ac,26)]
    assert all(ins(at-BASE).m=='lh'and ins(at-BASE).simm-disp==-0x2cd0 for at,disp in inputs)
    for at,word in [(0x41a740,0x30632000),(0x41a78c,0x30634000),(0x41d10c,0x30632000)]:
        assert ins(at-BASE).w==word,hex(at)
    assert struct.unpack_from('<6I',data,0x64bd20-BASE) == (0x41a514,0x41a538,0x41a55c,0x41a580,0x41a5a4,0x41a5c8)
    calls, unsupported = collections.defaultdict(set), {}
    fixed={}
    def check(at):
        x=ins(at)
        try:
            compiler.emit_branch(x,ins(at+4)) if compiler.control(x) else compiler.scalar(x)
        except ValueError as error:
            unsupported[f'{BASE+at:X}']={'word':f'{x.w:08X}','instruction':str(x),'error':str(error)}
        if x.op in (2,3) and not LO <= x.tgt-BASE < HI:
            calls[x.tgt].add(BASE+at)
        target=fixed_target(ins,x)
        if target is not None:
            fixed[f'{BASE+at:X}']=f'{target:X}'
            if not LO<=target-BASE<HI:calls[target].add(BASE+at)
        return x
    for at in range(LO,HI,4):check(at)
    todo=[p-BASE for p in set(calls)|set(CALLBACKS) if BASE+0x80 <= p < BASE+end and p not in SCHEDULER]
    seen=set()
    while todo:
        at=todo.pop()
        if at in seen or LO<=at<HI or not 0x80<=at<end:continue
        assert len(seen)<100000,'Gem Fighter helper graph escaped its source bound'
        x=check(at);seen.add(at)
        if x.op in (2,3):
            seen.add(at+4)
            if x.tgt not in SCHEDULER:todo.append(x.tgt-BASE)
            if x.op==3:todo.append(at+8)
        elif x.op==0 and x.fn in (8,9):
            seen.add(at+4)
            target=fixed_target(ins,x)
            if target is not None and target not in SCHEDULER:todo.append(target-BASE)
            if x.fn==9:todo.append(at+8)
        elif x.op in (1,4,5,6,7):
            seen.add(at+4);todo.extend([at+4+x.simm*4,at+8])
        else:todo.append(at+4)
    for at in sorted(seen):check(at)
    def group(address):
        result=[]
        for n in range(100):
            item,flags,x,y,p=struct.unpack_from('<HHhhI',data,address-BASE+n*12)
            assert BASE<=p<BASE+len(data),hex(address)
            endstr=data.index(0,p-BASE);raw=data[p-BASE:endstr]
            assert len(raw)<=400
            result.append({'descriptor':f'{address+n*12:X}','index':item,'flags':flags,'x':x,'y':y,
                           'label':unicodedata.normalize('NFKC',raw.decode('shift_jis'))})
            if item&128:return result
        raise ValueError('Unbounded original Gem Fighter menu group')
    lists=[]
    for n in range(200):
        p=struct.unpack_from('<I',data,0x43b660-BASE+n*4)[0]
        try:rows=group(p)
        except (AssertionError,UnicodeDecodeError,ValueError,struct.error):break
        lists.append(rows)
    assert [r['label']for r in lists[1]] == ['GAME OPTION','CONTROLLER SETTINGS','SOUND OPTION','DISPLAY ADJUST','SAVE/LOAD','EXIT']
    hidden={str(n):r[0]['label']for n,r in enumerate(lists) if r[0]['label']in ['SECRET OPTION','EXTRA OPTION (1)','EXTRA OPTION (2)','EXTRA OPTION (3)','EXTRA OPTION (4)','COLOR EDIT']}
    profiles=[]
    for at in range(LO,HI,4):
        x=ins(at)
        if x.op==3 and x.tgt==0x1cd540:
            window=[ins(p)for p in range(at-8,at,4)]
            profile=next(i.imm for i in window if i.w>>16==0x2404)
            profiles.append(profile)
    assert profiles==[6,6],profiles
    report={'checkpoint':184,'source_module':536,'source_bytes':len(data),'source_sha256':SHA,
            'source_path':str(path.relative_to(ROOT)),'header_words':[f'{x:X}'for x in struct.unpack_from('<7I',data)],
            'root':'41A180','main_span':['41A180','41FA00'],'main_words':(HI-LO)//4,'helper_words':len(seen),
            'source_pins':{f'{a:X}':f'{w:08X}'for a,w in pins.items()},'list_table':'43B660','lists':lists,
            'hidden_root_descriptors':hidden,'native_RAM_base':'668000','state_pointer':'64C8C0','state':'64C8D0',
            'root_routes':'64BD20','controller_profile':6,'scheduler':{f'{p:X}':v for p,v in SCHEDULER.items()},
            'scheduler_signed_low_16_verified':True,
            'sprite_table':'42C050','sprite_callbacks':[f'{v:X}'for v in CALLBACKS],
            'sprite_table_signed_low_16_verified':True,'graphics_ready':'668115',
            'source_fixed_indirect_targets':fixed,
            'graphics_barrier_returns':['22F688','22F788'],'color_actor':'668400',
            'color_palette':'68C000','color_packets':['670000','672000'],
            'menu_input_displacement':'D330(-2CD0)','source_merged_input_fields':{'held':'D344','pulse':'D348','confirm':'D34A'},
            'hidden_entry_modifiers':{'Secret':'4000','Extra':'2000','Color':'2000'},
            'rejected_reference_attempt':'Audit01 incorrectly added unsigned low halves81F0/83C0/8640 toLUI23. Actual signed ADDIU targets are2281F0/2283C0/228640; no production wiring existed.',
            'unsupported_shared_emitter':unsupported,
            'external_services':{f'{p:X}':[f'{at:X}'for at in sorted(sites)]for p,sites in sorted(calls.items())if p-BASE not in seen},
            'shared_emitter_sha256':hashlib.sha256(Path(compiler.__file__).read_bytes()).hexdigest(),
            'script_sha256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'source_only':True,
            'sprite_callback_inventory_pending':False,'palette_and_records_contract_pending':False,
            'player_wiring':False,'runtime_verified':False,'Alpha3_Upper_save_code_changed':False}
    out=ROOT/'evidence/gemfighter184/Original_Menu_Source_Audit.json';out.parent.mkdir(parents=True,exist_ok=True)
    out.write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n')
    print(json.dumps({k:v for k,v in report.items()if k not in ('lists','external_services')},indent=2))

if __name__=='__main__':main()
