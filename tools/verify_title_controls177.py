"""Original fixed title confirmation is independent of battle button profiles."""
import hashlib,json,struct
from pathlib import Path
from verified_module import ROOT,load_module
from verify_gold_controls159 import InputKernel

class ObservedKernel(InputKernel):
    def __init__(self,module):super().__init__(module);self.reads=set()
    def load(self,at,n):self.reads.add((at,n));return super().load(at,n)

def main():
    rows=[];vectors=bytearray()
    for title,index,start,end,profile in [('Gold',526,0x3003e8,0x300520,0x60),('Alpha2',543,0x2c4868,0x2c49a0,0x80)]:
        _,module=load_module(index);cases=0
        for seed in range(256):
            p1=seed*257;p2=(seed*53)^0xa55a
            for before in range(4):
                for now in range(4):
                    expected=[(p1&0x1100)|(0x8000 if(~before&now)&1 else 0),(p2&0x1100)|(0x8000 if(~before&now)&2 else 0)]
                    for assignment in [0,17]:
                        k=ObservedKernel(module);native=0x1000000;saved=0x2000000
                        k.store(0x70001114,native,4);k.store(0x19e438,saved,4)
                        for i in range(16):k.store(saved+profile+i,assignment,1)
                        k.store(native-0x29fc,p1,2);k.store(native-0x29fa,p2,2)
                        k.store(native+98,before,1);k.store(native+99,now,1)
                        k.run(start,end,stop_at_end=True)
                        actual=[k.load(native-0x29f0,2),k.load(native-0x29ee,2)]
                        assert actual==expected,(title,seed,before,now,assignment,actual,expected)
                        assert all(not(saved<=at<saved+0x3000)and at!=0x19e438 for at,n in k.reads)
                        vectors.extend(struct.pack('<HHBBHH',p1,p2,before,now,*actual));cases+=1
        rows.append({'title':title,'module':index,'module_sha256':hashlib.sha256(module).hexdigest(),'source_range':[f'{start:X}',f'{end:X}'],'source_range_sha256':hashlib.sha256(module[start-0x1f0000:end-0x1f0000]).hexdigest(),'executed_cases':cases,'profile_assignments_compared':[0,17],'profile_memory_read':False,'original_fixed_confirm_mask':'1100','native_title_mode_word':4})
    p=ROOT/'cache/tests/original_title_control_vectors177.bin';p.write_bytes(vectors)
    proof={'original_titles':rows,'vectors_sha256':hashlib.sha256(vectors).hexdigest(),'source_script_sha256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'runtime_decoder':False,'finding':'The original title selector consumes fixed raw button edges, not the per-fighter battle assignments. Do not remap its controls through a battle profile.'}
    (ROOT/'evidence/alpha2177/Original_Title_Control_Audit.json').write_text(json.dumps(proof,indent=2)+'\n');print(json.dumps(proof,indent=2))

if __name__=='__main__':main()
