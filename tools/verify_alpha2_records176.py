"""Read-only original Alpha2 record-import loops; private oracle only."""
import struct,json,hashlib
from pathlib import Path
from verified_module import load_module,ROOT
from verify_training_dispatch import TrainingKernel

class ImportKernel(TrainingKernel):
    def execute(self,pc):
        w=struct.unpack_from('<I',self.module,pc-0x1f0000)[0]
        if w>>26==11:
            s,t=w>>21&31,w>>16&31;imm=w&65535;imm=imm-65536 if imm&32768 else imm
            self.r[t]=int((self.r[s]&((1<<64)-1))<(imm&((1<<64)-1)));self.r[0]=0;return None
        return super().execute(pc)

def main():
    _,module=load_module(543);sha=lambda b:hashlib.sha256(b).hexdigest()
    assert sha(module)=='e89c078ac6da0f7483ef4928573996a51fc0f08be140bd802b4542590dc798aa'
    vectors=bytearray()
    for seed in range(64):
        k=ImportKernel(module);native=0x1000000;saved=0x2000000
        k.store(0x70001114,native,4);k.store(0x19e438,saved,4)
        data=bytes((seed*53+i*37)&255 for i in range(224))
        for i,v in enumerate(data):k.store(saved+0x1ebc+i,v,1)
        k.store(saved+0x1e9a,seed,1)
        for i in range(256):k.store(native+0x5f60+i,0xa5,1)
        k.store(native+0x60e0,0xa5a5,2);pc=0x4d2498
        for _ in range(5000):
            if pc==0x4d25e0:break
            assert 0x4d2498<=pc<0x4d25e0
            control=k.execute(pc)
            if control is None:pc+=4
            else:
                assert k.execute(pc+4)is None
                kind,pc=control;assert kind=='branch'
        else:raise ValueError('Original Alpha2 import did not terminate')
        actual=bytes(k.load(native+0x5f60+i,1)for i in range(256))
        expected=data[:80]+bytes(16)+data[80:160]+bytes(16)+data[160:]
        assert actual==expected and k.load(native+0x60e0,2)==seed
        vectors.extend(actual+struct.pack('<H',seed))
    (ROOT/'cache/tests/alpha2_record_import_vectors176.bin').write_bytes(vectors)
    proof={'source_module_sha256':sha(module),'source_range':['4D2498','4D25E0'],'executed_vectors':64,
           'saved_groups':[['1EBC',80],['1F0C',80],['1F5C',64]],'native_groups':[['FFDF60',80],['FFDFC0',80],['FFE020',64]],
           'transient_native_zero_slots':[['FFDFB0',16],['FFE010',16]],'native_count_word':'FFE0E0','saved_count_low_byte':'1E9A',
           'matches_shared_record_restore_contract':True,'vectors_sha256':sha(vectors),'runtime_decoder':False,
           'source_script_sha256':sha(Path(__file__).read_bytes()),'kernel_sha256':sha((ROOT/'tools/verify_training_dispatch.py').read_bytes())}
    (ROOT/'evidence/alpha2176/Original_Record_Import_Audit.json').write_text(json.dumps(proof,indent=2)+'\n');print(json.dumps(proof,indent=2))

if __name__=='__main__':main()
