"""Gem Fighter original scalar/flag/record/color-copy reference vectors."""
import hashlib
import itertools
import json
from pathlib import Path
import struct

from verified_module import ROOT,load_module
from verify_training_dispatch import TrainingKernel,BASE

SHA='4948432b449ebc01244a59a5ff3f443577426577a5f4baacd4cc86ba8f90b984'

def block(k,start,end,memmove=False):
    pc=start
    for _ in range(10000):
        if pc==end:return
        if not start<=pc<end:raise ValueError(f'Gem source block escaped at{pc:X}')
        control=k.execute(pc)
        if control is None:pc+=4;continue
        if k.execute(pc+4)is not None:raise ValueError('Control in source delay slot')
        kind,target=control
        if kind=='call':
            if not memmove or target!=0x118a60:raise ValueError(f'Unapproved source call{target:X}')
            source,dest,count=k.r[5],k.r[4],k.r[6]
            if count>0x3000:raise ValueError('Unbounded original copy')
            data=bytes(k.load(source+n,1)for n in range(count))
            for n,value in enumerate(data):k.store(dest+n,value,1)
            k.r[2]=dest;pc+=8
        elif kind=='branch':pc=target
        else:raise ValueError('Unexpected source return')
    raise ValueError('Source reference instruction limit')

def main():
    _,module=load_module(536);sha=lambda b:hashlib.sha256(b).hexdigest()
    assert sha(module)==SHA
    native,saved=0x1008000,0x2000000
    maxima=[7,3,4,4,2,1];destinations=[0x120,0x121,0x160,0x15b,0x122,0x124]
    def kernel():
        k=TrainingKernel(module);k.store(0x70001114,native,4);k.store(0x19e438,saved,4);return k
    vectors=ROOT/'cache/tests';vectors.mkdir(parents=True,exist_ok=True)
    scalar=bytearray(b'GEMSCL01'+struct.pack('<I',4800))
    for values in itertools.product(*(range(n+1)for n in maxima)):
        k=kernel()
        for n,value in enumerate(values):k.store(saved+0x1dbc+n,value,1)
        block(k,0x41f6e4,0x41f788)
        out=bytes(k.load(native+at,1)for at in destinations)
        expected=bytes([*values[:4],values[4]+1,values[5]])
        assert out==expected,(values,out,expected)
        scalar+=bytes(values)+out
    (vectors/'gemfighter_scalar_vectors184.bin').write_bytes(scalar)
    flags=bytearray(b'GEMFLG01'+struct.pack('<I',21*256));readers=[]
    for reader in range(21):
        address=0x41fac0+reader*0x30;disp=0xd48f+reader//7;mask=1<<(reader%7)
        words=struct.unpack_from('<8I',module,address-BASE)
        assert words[2]==0x80420000|disp and words[5]==0x30420000|mask
        for value in range(256):
            k=kernel();k.store(native+disp-65536,value,1);k.r[31]=0xbadf00
            assert k.run(address,address+0x28)==0xbadf00
            out=k.load(0x70001150,4);assert out==value&mask
            flags+=bytes([reader,value,out,mask])
        readers.append({'source':f'{address:X}','saved':f'{0x1dc6+reader//7:X}',
                        'native_byte':f'{((0xff8000+disp-65536)^1):X}','mask':mask})
    (vectors/'gemfighter_extra_vectors184.bin').write_bytes(flags)
    extended=bytearray(b'GEMSEC01'+struct.pack('<I',128))
    for seed in range(128):
        k=kernel();secret=bytes((seed*53+n*29)&255 for n in range(8));extra=bytes((seed*37+n*71)&255 for n in range(3))
        for n,v in enumerate(secret):k.store(saved+0x1dcc+n,v,1)
        for n,v in enumerate(extra):k.store(saved+0x1dc6+n,v,1)
        block(k,0x41f798,0x41f7e0,memmove=True)
        result=bytes(k.load(native-0x2b9e+n,1)for n in range(8))+bytes(k.load(native-0x2b71+n,1)for n in range(3))
        assert result==secret+extra;extended+=secret+extra+result
    (vectors/'gemfighter_secret_vectors184.bin').write_bytes(extended)
    records=bytearray(b'GEMREC01'+struct.pack('<I',64))
    for seed in range(64):
        k=kernel();first=bytes((seed*13+n*23)&255 for n in range(80));second=bytes((seed*47+n*31)&255 for n in range(80))
        for n,v in enumerate(first):k.store(native+0x723c+n,v,1)
        for n,v in enumerate(second):k.store(native+0x729c+n,v,1)
        block(k,0x41fa10,0x41faa4)
        result=bytes(k.load(saved+0x1dec+n,1)for n in range(80))+bytes(k.load(saved+0x1e3c+n,1)for n in range(80))
        assert result==first+second;records+=first+second+result
    (vectors/'gemfighter_record_vectors184.bin').write_bytes(records)
    palette_original=module[0x541540-BASE:0x541540-BASE+12*640]
    program=(ROOT/'cache/anthology/recovered_ro7/program.bin').read_bytes()
    swapped=bytearray(len(palette_original));swapped[::2]=palette_original[1::2];swapped[1::2]=palette_original[::2]
    assert program[0x172680:0x172680+len(swapped)]==swapped
    colors=bytearray(b'GEMPAL01'+struct.pack('<I',128))
    for seed in range(128):
        k=kernel();saved_colors=bytes((seed*97+n*31)&255 for n in range(12*32))
        for n,v in enumerate(saved_colors):k.store(saved+0x2d00+n,v,1)
        block(k,0x41f924,0x41f9cc)
        result=bytes(k.load(0x541540+n,1)for n in range(12*640));expected=bytearray(palette_original)
        for char in range(12):expected[char*640:char*640+30]=saved_colors[char*32:char*32+30]
        assert result==expected;colors+=saved_colors+result
    (vectors/'gemfighter_palette_vectors184.bin').write_bytes(colors)
    report={'module':536,'source_sha256':SHA,'scalar_source':['41F6E4','41F788'],'scalar_cases':4800,
            'visible_maxima':maxima,'scalar_saved':'1DBC..1DC1','native_source_offsets':[f'{x:X}'for x in destinations],
            'native_XOR1_bytes':[f'{(0xff8000+x)^1:X}'for x in destinations],
            'rounds_native_add':1,'extra_cases':5376,'extra_readers':readers,'opaque_Extra_high_bits_preserved':True,
            'secret_source':['41F798','41F7E0'],'secret_cases':128,'secret_saved':'1DCC..1DD3','secret_native_source':'D462..D469',
            'record_source':['41FA10','41FAA4'],'record_cases':64,'record_bytes':160,
            'record_saved_regions':['1DEC..1E3C','1E3C..1E8C'],'record_native_source_regions':['723C..728C','729C..72EC'],
            'palette_source':['41F924','41F9CC'],'palette_cases':128,'palette_bytes':7680,'palette_characters':12,
            'palette_source_at':'541540','palette_native_program_offset':'172680','saved_palette_offset':'2D00',
            'palette_character_stride':640,'palette_mutable_bytes_per_character':30,
            'palette_original_sha256':sha(palette_original),'source_execution_only':True,
            'production_settings_controls_records_colors_verified':False,
            'rejected_reference_attempt':'Attempt01 omitted the required LUI7000 at41F798, so its Secret block setup was invalid. Corrected source boundary; no production behavior changed.',
            'vectors':{name:{'bytes':len(v),'sha256':sha(v)}for name,v in [('scalar',scalar),('extra',flags),('secret',extended),('records',records),('palette',colors)]},
            'generator_sha256':sha(Path(__file__).read_bytes()),'base_kernel_sha256':sha((ROOT/'tools/verify_training_dispatch.py').read_bytes())}
    (ROOT/'evidence/gemfighter184/Original_Data_Oracle.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
