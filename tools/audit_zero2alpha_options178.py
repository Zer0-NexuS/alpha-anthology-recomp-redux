"""Read-only Zero2Alpha native-option source vectors; no player wiring claim."""
import hashlib,itertools,json,struct,sys,unicodedata
from pathlib import Path
from verified_module import load_module,ROOT
from verify_training_dispatch import TrainingKernel,BASE
sys.path.insert(0,str(ROOT/'third_party/hsfa/src/hsfa'))
import mips

def main():
    path,module=load_module(348);digest=hashlib.sha256(module).hexdigest()
    assert digest=='7eeac4c77041f3498b0ab7aecef841978d3687cf1880456e5a95a3ce93121e54'
    out=ROOT/'evidence/zero2alpha178';out.mkdir(exist_ok=True)
    vectors=bytearray();copies=0
    for options in itertools.product(range(8),range(4),range(5),range(5),range(3),range(2)):
        k=TrainingKernel(module);k.store(0x70001114,0x1000000,4);k.store(0x19e438,0x2000000,4)
        for n,v in enumerate(options):k.store(0x2000e4c+n,v,1)
        k.run(BASE+0x3002f4,BASE+0x3003a8,stop_at_end=True)
        result=bytes(k.load(0x1000000+n,1)for n in [0xa0,0xa1,0xa2,0xa3,0xa4,0xbb,0x98])
        assert result==bytes(options[:4])+bytes([options[4]+1,options[5],1])
        vectors.extend(bytes(options)+result);copies+=1
    flags=[]
    for n in range(14):
        at=0x300820+0x30*n;ins=list(mips.decode(module,at,at+0x28))
        load=next(x for x in ins if x.m=='lb');mask=next(x.imm for x in ins if x.m=='andi')
        assert load.rs==2 and load.simm==(-0x28ab+(n>=8)) and mask==1<<(n if n<8 else n-8)
        for v in range(256):
            k=TrainingKernel(module);k.r[31]=0x12345678;k.store(0x70001114,0x1000000,4);k.store(0x1000000+load.simm,v,1)
            assert k.run(BASE+at,BASE+at+0x28)==0x12345678
            result=k.load(0x70001150,4);assert result==v&mask
            vectors.extend(struct.pack('<BBI',n,v,result))
        flags.append(dict(file_address=f'{at:X}',native_ram=f'{(0xff8000+load.simm)^1:X}',mask=mask))
    data=ROOT/'cache/tests/zero2alpha_option_vectors178.bin';data.write_bytes(vectors)
    proof=dict(passed=True,game='Zero2Alpha',module=348,original_module_sha256=digest,
               scalar_source=['4F02F4','4F03A8'],scalar_vectors=copies,
               native_scalar_addresses=['FF80A1','FF80A0','FF80A3','FF80A2','FF80A5','FF80BA'],
               original_flag_vectors=14*256,flag_readers=flags,extra_saved_bytes=3,
               native_extra_flag_count=14,source_second_flag_mask=63,
               vector_bytes=len(vectors),vector_sha256=hashlib.sha256(vectors).hexdigest(),
               source_script_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),runtime_decoder=False)
    (out/'Native_Option_Source_Audit.json').write_text(json.dumps(proof,indent=2)+'\n')
    print(json.dumps(proof,indent=2))

if __name__=='__main__':main()
