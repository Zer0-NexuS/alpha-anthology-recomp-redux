"""Original Gem Fighter 32-bit masks/mode and record-import source vectors."""
import hashlib
import json
from pathlib import Path
import struct
from verified_module import ROOT,load_module
from verify_training_dispatch import TrainingKernel,MASK,sx,BASE
from audit_gemfighter_data184 import block,SHA

class GemKernel(TrainingKernel):
    def execute(self,pc):
        word=struct.unpack_from('<I',self.module,pc-BASE)[0]
        if word>>26==0x0b:
            source,target=word>>21&31,word>>16&31
            self.r[target]=int((self.r[source]&MASK)<(sx(word&65535,16)&MASK))
            self.r[0]=0;return None
        if word>>26==7:
            source=word>>21&31
            return ('branch',pc+4+sx(word&65535,16)*4 if sx(self.r[source],64)>0 else pc+8)
        return super().execute(pc)

def main():
    _,module=load_module(536);sha=lambda b:hashlib.sha256(b).hexdigest();assert sha(module)==SHA
    native,saved=0x1008000,0x2000000
    def kernel():
        k=GemKernel(module);k.store(0x70001114,native,4);k.store(0x19e438,saved,4);return k
    extended=bytearray(b'GEMEXT01'+struct.pack('<I',256))
    for seed in range(256):
        first=(seed*0x172639ab+0x89abcdef)&0xffffffff
        second=(seed*0x3197ad53+0xfedcba98)&0xffffffff
        k=kernel();k.store(saved+0x124,first,4);k.store(saved+0x128,second,4);k.store(saved+0x1dcb,seed,1)
        block(k,0x41f8dc,0x41f924)
        before=struct.pack('<IIB',first,second,seed)
        after=bytes(k.load(native-0x2b94+n,1)for n in range(8))+bytes([k.load(native-0x2b73,1)])
        assert after==before;extended+=before+after
    imports=bytearray(b'GEMRIM01'+struct.pack('<I',64))
    for seed in range(64):
        k=kernel();records=bytes((seed*37+n*53)&255 for n in range(160))
        for n,value in enumerate(records):k.store(saved+0x1dec+n,value,1)
        for n in range(192):k.store(native+0x723c+n,0xa5,1)
        block(k,0x41f7f8,0x41f8d4)
        result=bytes(k.load(native+0x723c+n,1)for n in range(192))
        assert result==records[:80]+bytes(16)+records[80:]+bytes(16)
        imports+=records+result
    versus=[]
    for first in range(2):
        for second in range(2):
            k=kernel();k.store(saved+0x1dc2,first,1);k.store(saved+0x1dc3,second,1)
            block(k,0x427910,0x427940)
            assert k.load(native-0x2bf0,1)==first and k.load(native-0x2bef,1)==second
            versus.append([first,second])
    branches=[]
    target_at=lambda address:address+4+sx(struct.unpack_from('<I',module,address-BASE)[0]&65535,16)*4
    zero_target,positive_target=target_at(0x220120),target_at(0x220130)
    for value in range(256):
        k=kernel();k.store(native-0x2b73,value,1)
        target=k.run(0x2200f4,0x220138,stop_at=(0x220138,positive_target,zero_target))
        assert target==(zero_target if value==0 else positive_target if value<128 else 0x220138)
        branches.append(target)
    paths=ROOT/'cache/tests';paths.mkdir(parents=True,exist_ok=True)
    (paths/'gemfighter_extended_vectors184.bin').write_bytes(extended)
    (paths/'gemfighter_record_import_vectors184.bin').write_bytes(imports)
    proof={'module':536,'module_sha256':SHA,'extended_source':['41F8DC','41F924'],'extended_cases':256,
           'mask_saved':['124','128'],'mask_bits_each':32,'mask_native_source':['D46C','D470'],
           'mode_saved':'1DCB','mode_native_source':'D48D','raw_mode_values_exhausted':256,
           'UI_mode_valid_values_not_inferred_from_raw_copy':True,
           'mode_reader_source':['2200F4','220138'],'mode_reader_cases':256,
           'mode_reader_semantics':'Zero/positive/negative signed-byte dispatch, no selector table in this block. Preserve all raw byte values; original date choices do not establish this field as a date index.',
           'mode_reader_destinations':[f'{x:X}'for x in sorted(set(branches))],
           'mode_reader_results_sha256':sha(struct.pack('<256I',*branches)),
           'versus_source':['427910','427940'],'versus_saved':['1DC2','1DC3'],
           'versus_native_source':['D410','D411'],'versus_cases':versus,
           'record_import_source':['41F7F8','41F8D4'],'record_import_cases':64,'record_bytes':160,
           'native_destination_bytes_including_clears':192,'cleared_native_source_slots':['728C..729C','72EC..72FC'],
           'vectors':{'extended':{'bytes':len(extended),'sha256':sha(extended)},
                      'record_import':{'bytes':len(imports),'sha256':sha(imports)}},
           'source_execution_only':True,'production_contract_verified':False,'script_sha256':sha(Path(__file__).read_bytes()),
           'test_only_SLTIU_extension':True,'rejected_attempt01':'Original import usesSLTIU at41F838; generic bounded test kernel lacks that opcode. Added local exact unsigned comparison; no production change.',
           'block_kernel_sha256':sha((ROOT/'tools/audit_gemfighter_data184.py').read_bytes())}
    (ROOT/'evidence/gemfighter184/Original_Extended_Oracle.json').write_text(json.dumps(proof,indent=2)+'\n')
    print(json.dumps(proof,indent=2))

if __name__=='__main__':main()
