"""Bounded independent original-source vectors for Alpha3's native settings."""
import hashlib,itertools,json,struct
from pathlib import Path
from verified_module import ROOT,load_module
from verify_training_dispatch import TrainingKernel

def main():
    _,module=load_module(253);sha=lambda b:hashlib.sha256(b).hexdigest()
    assert sha(module)=='73eb766c1107d2d830829cda2c2464cd767d3df25ccd5c9d219872a986c9cb7c'
    native,saved=0x1008000,0x2000000
    offsets=[0xa0,0xa1,0xa2,0xa3,0xde,0xdf,0xa4,0xbb,0x98]
    maxima=[7,3,4,4,2,2,1]
    scalar=bytearray(b'A3NSCL01'+struct.pack('<I',14400));cases=0
    for values in itertools.product(*(range(n+1)for n in maxima)):
        k=TrainingKernel(module);k.store(0x70001114,native,4);k.store(0x19e438,saved,4)
        for n,value in enumerate(values):k.store(saved+0x33c+n,value,1)
        secondary=(cases*53+37)&255;k.store(saved+0x343,secondary,1)
        k.run(0x5799bc,0x579a8c,stop_at_end=True)
        result=bytes(k.load(native+offset,1)for offset in offsets)
        assert result==bytes(values)+bytes([secondary,1])
        scalar+=bytes(values)+bytes([secondary])+result;cases+=1
    assert cases==14400
    (ROOT/'cache/tests/alpha3_scalar_vectors181.bin').write_bytes(scalar)
    flag=bytearray(b'A3NFLG01'+struct.pack('<I',17*256));readers=[]
    for reader in range(17):
        at=0x57a3f0+reader*0x30;byte,bit=divmod(reader,6);displacement=-0x3e5b+byte;mask=1<<bit
        assert struct.unpack_from('<I',module,at-0x1f0000+8)[0]==0x8042c1a5+byte
        assert struct.unpack_from('<I',module,at-0x1f0000+20)[0]==0x30420000|mask
        for value in range(256):
            k=TrainingKernel(module);k.store(0x70001114,native,4);k.r[31]=0xbadf00;k.store(native+displacement,value,1)
            assert k.run(at,at+0x28)==0xbadf00
            result=k.load(0x70001150,4);assert result==value&mask
            flag+=bytes([reader,value,result,mask])
        readers.append({'source':f'{at:X}','saved':f'{0x346+byte:X}','native_byte':f'{((0xff8000+displacement)^1):X}','mask':mask})
    (ROOT/'cache/tests/alpha3_extra_source_vectors181.bin').write_bytes(flag)
    versus=[]
    for p1,p2 in itertools.product(range(2),repeat=2):
        k=TrainingKernel(module);k.store(0x70001114,native,4);k.store(0x19e438,saved,4)
        k.store(saved+0x344,p1,1);k.store(saved+0x345,p2,1);k.run(0x580f08,0x580f38,stop_at_end=True)
        assert k.load(native-0x3ef0,1)==p1 and k.load(native-0x3eef,1)==p2
        versus.append([p1,p2])
    derived=[]
    for value in range(256):
        k=TrainingKernel(module);k.store(0x70001114,native,4);k.store(native-0x3e8a,value,1)
        k.store(native+0xbb,0xa5,1);k.call_ranges={0x5721b0:0x5721d8}
        k.run(0x579adc,0x579b14,stop_at_end=True)
        result=k.load(native+0xbb,1);assert result==int(not(value&128));derived.append(result)
    proof={'module':253,'module_sha256':sha(module),'scalar_source':['5799BC','579A8C'],'scalar_maxima':maxima,
           'scalar_cases':cases,'scalar_vector_sha256':sha(scalar),'secondary_343_is_opaque_and_copied_before_override':True,
           'native_scalar_byte_addresses':['FF80A1','FF80A0','FF80A3','FF80A2','FF80DF','FF80DE','FF80A5'],
           'rounds_are_copied_without_plus_one':True,'readiness_native':'FF8099',
           'extra_source_readers':readers,'extra_vector_cases':17*256,'extra_vector_sha256':sha(flag),'opaque_extra_high_bits_preserved':True,
           'versus_source':['580F08','580F38'],'versus_saved':['344','345'],'versus_native':['FF4111','FF4110'],'versus_cases':versus,
           'secondary_override_source':['579ADC','579B14'],'secondary_flag_reader':'5721B0','secondary_flag_source_offset':'C176',
           'secondary_flag_saved':'350','secondary_flag_native':'FF4177','secondary_mask':128,'secondary_native':'FF80BA',
           'secondary_effective_rule':'0 when Secret[4]&128, otherwise1; original overwrites raw343 copy',
           'secondary_override_cases':len(derived),'secondary_results_sha256':sha(bytes(derived)),
           'source_execution_only':True,'production_native_core_verified':False,'runtime_decoder':False,
           'script_sha256':sha(Path(__file__).read_bytes()),'kernel_sha256':sha((ROOT/'tools/verify_training_dispatch.py').read_bytes())}
    (ROOT/'evidence/alpha3181/Original_Alpha3_Data_Oracle.json').write_text(json.dumps(proof,indent=2)+'\n')
    print(json.dumps(proof,indent=2))
if __name__=='__main__':main()
