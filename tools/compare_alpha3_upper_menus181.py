"""Compare the original Anthology PS2 Alpha3/Upper menu descriptors and source."""
import hashlib,json,struct,sys,unicodedata
from pathlib import Path
from verified_module import ROOT,load_module
sys.path.insert(0,str(ROOT/'third_party/hsfa/src/hsfa'))
import mips
BASE=0x1f0000
PROFILES={
    'Alpha3':(253,'73eb766c1107d2d830829cda2c2464cd767d3df25ccd5c9d219872a986c9cb7c',0x573e20,0x57a3f0,0x59dc60,162),
    'Upper':(350,'da459df4a2fe73b4ad12253938ba10b0b1c4e8710a167566cb78423833491c8d',0x5f22e0,0x5f8020,0x626550,167)}
def group(data,at):
    rows=[]
    for n in range(100):
        index,flags,x,y,p=struct.unpack_from('<HHhhI',data,at-BASE+n*12)
        offset=p-BASE;assert 0<=offset<len(data)
        end=data.index(0,offset);assert end-offset<=300
        rows.append({'index':index,'flags':flags,'x':x,'y':y,'label':unicodedata.normalize('NFKC',data[offset:end].decode('shift_jis'))})
        if index&128:return rows
    raise ValueError('Original menu list escaped bounded descriptors')
def main():
    titles={}
    for name,(index,sha,lo,hi,table,suffix)in PROFILES.items():
        _,data=load_module(index);assert hashlib.sha256(data).hexdigest()==sha
        read=lambda n:group(data,struct.unpack_from('<I',data,table-BASE+4*n)[0])
        lists=[read(n)for n in range(131)]
        names=[read(n)[0]['label']for n in range(131,suffix)]
        storage=[read(n)for n in range(suffix,suffix+4)]
        defaults=[]
        for x in mips.decode(data,lo-BASE,hi-BASE):
            if x.op==3 and x.tgt==0x1cd540:
                word=struct.unpack_from('<I',data,x.va-8)[0];assert word>>16==0x2404;defaults.append(word&65535)
        assert len(defaults)==2 and len(set(defaults))==1
        titles[name]={'module':index,'module_sha256':sha,'root_task':f'{lo:X}','main_instruction_words':(hi-lo)//4,'list_table':f'{table:X}','controller_profile':defaults[0],'lists':lists,'color_name_list':names,'storage_suffix_lists':storage}
    a,b=titles['Alpha3'],titles['Upper'];differences=[]
    for n,(x,y)in enumerate(zip(a['lists'],b['lists'])):
        if x!=y:differences.append({'list':n,'Alpha3':x,'Upper':y})
    assert [r['list']for r in differences]==[40]
    assert [r['label']for r in a['lists'][40]][:2]==['98/06/29ver','98/07/27ver']
    assert b['lists'][40][0]['label']=='00/11/20ver'
    assert b['color_name_list'][:len(a['color_name_list'])]==a['color_name_list']
    added=b['color_name_list'][len(a['color_name_list']):]
    assert added==['GUILE','FEI-LONG','DEE-JAY','T.HAWK','SHIN AKUMA']
    assert a['storage_suffix_lists']==b['storage_suffix_lists']
    report={'scope':'Both original Anthology PS2 modules; source comparison','script_sha256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'common_fixed_lists_compared':131,'common_fixed_lists_identical':130,'common_fixed_rows_compared':sum(max(len(x),len(y))for x,y in zip(a['lists'],b['lists'])),'same_root_rows':a['lists'][1]==b['lists'][1],'different_lists':differences,'Alpha3_color_name_count':len(a['color_name_list']),'Upper_color_name_count':len(b['color_name_list']),'Upper_additional_Color_Edit_names':added,'storage_suffix_lists_identical':True,'source_modules':{k:{f:v for f,v in d.items()if f not in ['lists','storage_suffix_lists']}for k,d in titles.items()},'engineering_inference':'Share the common menu framework/services/presentation while preserving each title original presets, character resources, controller profile and saved-data bindings. Main original bodies differ in length and cannot be treated as identical solely from matching labels.','Upper_runtime_tested':False,'native_menu_completion_claim':False}
    out=ROOT/'evidence/alpha3181/Alpha3_Upper_Menu_Comparison.json';out.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()
