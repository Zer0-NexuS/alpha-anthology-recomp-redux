"""Read-only original Zero2Alpha record-import loops; private oracle only."""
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
    _,module=load_module(348);sha=lambda b:hashlib.sha256(b).hexdigest()
    assert sha(module)=='7eeac4c77041f3498b0ab7aecef841978d3687cf1880456e5a95a3ce93121e54'
    vectors=bytearray()
    for seed in range(64):
        k=ImportKernel(module);native=0x1000000;saved=0x2000000
        k.store(0x70001114,native,4);k.store(0x19e438,saved,4)
        data=bytes((seed*53+i*37)&255 for i in range(224))
        for i,v in enumerate(data):k.store(saved+0xe7c+i,v,1)
        k.store(saved+0xe5a,seed,1)
        for i in range(256):k.store(native+0x5f60+i,0xa5,1)
        k.store(native+0x60e0,0xa5a5,2);pc=0x4f0408
        for _ in range(5000):
            if pc==0x4f0550:break
            assert 0x4f0408<=pc<0x4f0550
            control=k.execute(pc)
            if control is None:pc+=4
            else:
                assert k.execute(pc+4)is None
                kind,pc=control;assert kind=='branch'
        else:raise ValueError('Original Zero2Alpha import did not terminate')
        actual=bytes(k.load(native+0x5f60+i,1)for i in range(256))
        expected=data[:80]+bytes(16)+data[80:160]+bytes(16)+data[160:]
        assert actual==expected and k.load(native+0x60e0,2)==seed
        vectors.extend(actual+struct.pack('<H',seed))
    (ROOT/'cache/tests/zero2alpha_record_import_vectors178.bin').write_bytes(vectors)
    proof={'source_module_sha256':sha(module),'source_range':['4F0408','4F0550'],'executed_vectors':64,
           'saved_groups':[['E7C',80],['ECC',80],['F1C',64]],'native_groups':[['FFDF60',80],['FFDFC0',80],['FFE020',64]],
           'transient_native_zero_slots':[['FFDFB0',16],['FFE010',16]],'native_count_word':'FFE0E0','saved_count_low_byte':'E5A',
           'matches_shared_record_restore_contract':True,'vectors_sha256':sha(vectors),'runtime_decoder':False,
           'source_script_sha256':sha(Path(__file__).read_bytes()),'kernel_sha256':sha((ROOT/'tools/verify_training_dispatch.py').read_bytes())}
    (ROOT/'evidence/zero2alpha178/Original_Record_Import_Audit.json').write_text(json.dumps(proof,indent=2)+'\n');print(json.dumps(proof,indent=2))

if __name__=='__main__':main()
