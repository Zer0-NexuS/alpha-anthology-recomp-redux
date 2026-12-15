"""Private, bounded execution of Upper e350's original controller helper."""
import hashlib,json,random,struct,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
DRAFT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from verify_training_dispatch import TrainingKernel,BASE,MASK

class InputKernel(TrainingKernel):
    # Same single NOR extension used by the established Gold input oracle.
    def execute(self,pc):
        word=struct.unpack_from('<I',self.module,pc-BASE)[0]
        if word>>26==0 and word&63==0x27:
            source,target,destination=word>>21&31,word>>16&31,word>>11&31
            self.r[destination]=(~(self.r[source]|self.r[target]))&MASK
            self.r[0]=0;return None
        return super().execute(pc)

def original(module,assignments,rapid,player,physical,phase):
    k=InputKernel(module);k.r[29]=0x1d10000;k.r[19]=0x1d00000;k.r[20]=rapid
    k.store(0x1d10050,player,4);k.store(0x1d10060,0x1d20000,4)
    k.store(0x9a0190+player,phase,1)
    for index,value in enumerate(assignments):k.store(0x1d00000+index,value,1)
    native_masks=struct.unpack_from('<8H',module,0x60ad30-BASE)
    raw_masks=[0x2000,0x8000,0x4000,0x1000,*native_masks[:6],0x800,0x100,*native_masks[6:]]
    raw=sum(mask for bit,mask in enumerate(raw_masks)if physical&(1<<bit));k.r[18]=raw
    pc=0x213c90
    for _ in range(2048):
        if pc==0x213eec:break
        if not 0x213c90<=pc<0x213eec:raise ValueError('Upper controller escaped the original source bound')
        control=k.execute(pc)
        if control is None:pc+=4
        else:
            if k.execute(pc+4)is not None:raise ValueError('Upper controller branch in delay slot')
            kind,pc=control
            if kind!='branch':raise ValueError('Unexpected Upper controller call/return')
    else:raise ValueError('Upper controller instruction limit')
    result=k.load(0x1d20000,2)
    return (physical&0xc00)|(result&15)|((result&0x700)>>4)|((result&0x7000)>>5),k.load(0x9a0190+player,1),raw

def main():
    from verified_module import load_module
    _,module=load_module(350)
    sha=lambda b:hashlib.sha256(b).hexdigest()
    assert sha(module)=='da459df4a2fe73b4ad12253938ba10b0b1c4e8710a167566cb78423833491c8d'
    rows=[];cases=0
    def case(assignments,rapid,sequence):
        nonlocal cases
        phase=[0,0];first=True;cases+=1
        for physical in sequence:
            for player in range(2):
                expected,phase[player],raw=original(module,assignments,rapid,player,physical,phase[player])
                rows.append(struct.pack('<BBBH8BHH',first,player,rapid,physical,*assignments,expected,raw));first=False
    bits=[4,5,6,7,8,9,12,13]
    for assignment in range(18):
        for slot in range(8):
            values=[0]*8;values[slot]=assignment
            for rapid in [0,1<<slot]:case(values,rapid,[1<<bits[slot]]*3+[0,1<<bits[slot],0])
    rng=random.Random(182)
    for _ in range(32):case([rng.randrange(18)for _ in range(8)],rng.randrange(256),[rng.randrange(0x4000)for _ in range(32)])
    data=b'UPNCTL01'+struct.pack('<I',len(rows))+b''.join(rows)
    out=DRAFT/'cache/tests/upper_controller_vectors182.bin';out.parent.mkdir(parents=True,exist_ok=True);out.write_bytes(data)
    proof=dict(module_sha256=sha(module),source_range=['213C90','213EEC'],physical_table='60AD30',
               action_table='60AD40',rapid_phase='9A0190',profile=4,cases=cases,rows=len(rows),both_players=True,
               assignments=18,slots=8,raw_pad_words=True,rapid_hold_release_select=True,runtime_decoder=False,
               vector_sha256=sha(data),generator_sha256=sha(Path(__file__).read_bytes()),
               base_kernel_sha256=sha((ROOT/'tools/verify_training_dispatch.py').read_bytes()),
               nor_extension_reference_sha256=sha((ROOT/'tools/verify_gold_controls159.py').read_bytes()),
               fresh_original_alpha_execution=True,title_entry=False,physical_rumble=False)
    (DRAFT/'evidence/upper182/Original_Upper_Controller_Vectors.json').write_text(json.dumps(proof,indent=2)+'\n')
    print(json.dumps(proof,indent=2))

if __name__=='__main__':main()
