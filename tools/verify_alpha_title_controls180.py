"""Original Alpha title confirmation uses raw edges, independent of battle profiles."""
import hashlib,json,struct,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
DRAFT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from verify_alpha_controls180 import InputKernel

class ObservedKernel(InputKernel):
    def __init__(self,module):super().__init__(module);self.reads=set()
    def load(self,at,n):self.reads.add((at,n));return super().load(at,n)

def main():
    module=(ROOT/'cache/menu/native-options/alpha.module').read_bytes()
    sha=lambda b:hashlib.sha256(b).hexdigest()
    assert sha(module)=='6049bda3a1196e0cc09d4a35ed1cd74259685c96bc7d38f75c1d4b29bd2be84d'
    start,end=0x1fdef8,0x1fe030;vectors=bytearray();cases=0
    for seed in range(256):
        p1=seed*257;p2=(seed*53)^0xa55a
        for before in range(4):
            for now in range(4):
                expected=[(p1&0x1100)|(0x8000 if(~before&now)&1 else 0),
                          (p2&0x1100)|(0x8000 if(~before&now)&2 else 0)]
                for assignment in [0,17]:
                    k=ObservedKernel(module);native,saved=0x1000000,0x2000000
                    k.store(0x70001114,native,4);k.store(0x19e438,saved,4)
                    for i in range(16):k.store(saved+0x10+i,assignment,1)
                    k.store(native-0x37fc,p1,2);k.store(native-0x37fa,p2,2)
                    k.store(native+0x5a,before,1);k.store(native+0x5b,now,1)
                    k.run(start,end,stop_at_end=True)
                    actual=[k.load(native-0x37f0,2),k.load(native-0x37ee,2)]
                    assert actual==expected,(seed,before,now,assignment,actual,expected)
                    assert all(not(saved<=at<saved+0x3000)and at!=0x19e438 for at,n in k.reads)
                    vectors.extend(struct.pack('<HHBBHH',p1,p2,before,now,*actual));cases+=1
    out=DRAFT/'cache/tests/alpha_title_control_vectors180.bin';out.write_bytes(vectors)
    proof=dict(module_sha256=sha(module),source_range=[f'{start:X}',f'{end:X}'],
               source_range_sha256=sha(module[start-0x1f0000:end-0x1f0000]),executed_cases=cases,
               profile=0,assignments_compared=[0,17],profile_memory_read=False,fixed_confirm_mask='1100',
               start_edge_offsets=['5A','5B'],raw_input_offsets=['C804','C806'],
               confirm_output_offsets=['C810','C812'],native_title_mode_word=4,
               vectors_sha256=sha(vectors),script_sha256=sha(Path(__file__).read_bytes()),
               kernel_sha256=sha((ROOT/'tools/verify_training_dispatch.py').read_bytes()),
               input_kernel_sha256=sha((DRAFT/'tools/verify_alpha_controls180.py').read_bytes()),
               runtime_decoder=False,production_title_entry=False,
               finding='Preserve original fixed title controls; do not map them through the battle profile.')
    (DRAFT/'evidence/alpha180/Original_Alpha_Title_Control_Audit.json').write_text(json.dumps(proof,indent=2)+'\n')
    print(json.dumps(proof,indent=2))

if __name__=='__main__':main()
