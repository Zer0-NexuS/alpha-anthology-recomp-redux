"""Private input vectors from Gold's original bounded controller instructions."""
import hashlib,json,random,struct
from pathlib import Path
from verified_module import load_module,ROOT
from verify_training_dispatch import TrainingKernel,BASE,MASK

class InputKernel(TrainingKernel):
    def execute(self,pc):
        word=struct.unpack_from('<I',self.module,pc-BASE)[0]
        if word>>26==0 and word&63==0x27:
            source,target,destination=word>>21&31,word>>16&31,word>>11&31
            self.r[destination]=(~(self.r[source]|self.r[target]))&MASK
            self.r[0]=0
            return None
        return super().execute(pc)

def original(module,assignments,rapid,player,physical,phase):
    k=InputKernel(module);k.r[29]=0x1d10000;k.r[19]=0x1d00000;k.r[20]=rapid
    k.store(0x1d10050,player,4);k.store(0x1d10060,0x1d20000,4)
    k.store(0x7832f0+player,phase,1)
    for index,value in enumerate(assignments):k.store(0x1d00000+index,value,1)
    native_masks=struct.unpack_from('<8H',module,0x4f9680-BASE)
    raw_masks=[0x2000,0x8000,0x4000,0x1000,*native_masks[:6],0x800,0x100,*native_masks[6:]]
    raw=sum(mask for bit,mask in enumerate(raw_masks)if physical&(1<<bit));k.r[18]=raw
    pc=0x4a4168
    for _ in range(2048):
        if pc==0x4a43bc:break
        if not 0x4a4168<=pc<0x4a43bc:raise ValueError('Controller oracle escaped source bound')
        control=k.execute(pc)
        if control is None:pc+=4
        else:
            if k.execute(pc+4)is not None:raise ValueError('Controller branch in delay slot')
            kind,pc=control
            if kind!='branch':raise ValueError('Unexpected original input call/return')
    else:raise ValueError('Controller oracle instruction limit')
    result=k.load(0x1d20000,2)
    return (physical&0xc00)|(result&15)|((result&0x700)>>4)|((result&0x7000)>>5),k.load(0x7832f0+player,1),raw

def main():
    path,module=load_module(526)
    assert hashlib.sha256(module).hexdigest()=='38946309c1a01b3ea0c63465c12e21fdec6a178dcd67e3a12e789f26b59c20c5'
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
    rng=random.Random(159)
    for _ in range(32):
        values=[rng.randrange(18)for _ in range(8)];rapid=rng.randrange(256)
        sequence=[rng.randrange(0x4000)for _ in range(32)]
        case(values,rapid,sequence)
    data=b'GLDCTL02'+struct.pack('<I',len(rows))+b''.join(rows)
    output=ROOT/'cache/tests/gold_controller_vectors159.bin';output.write_bytes(data)
    record=dict(original_module_sha256=hashlib.sha256(module).hexdigest(),original_source_range=['4A4168','4A43BC'],
                original_physical_table='4F9680',original_actions_table='4F9690',original_profile=5,
                cases=cases,rows=len(rows),both_players=True,all_eighteen_assignments=True,all_eight_physical_slots=True,
                rapid_hold_release_and_select=True,raw_pad_words=True,original_directions_executed=True,vector_sha256=hashlib.sha256(data).hexdigest(),
                generator_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
                kernel_sha256=hashlib.sha256((ROOT/'tools/verify_training_dispatch.py').read_bytes()).hexdigest(),
                runtime_decoder=False,scope='private source oracle; not Windows runtime or hardware input')
    (ROOT/'reference/gold_controller_vectors159.json').write_text(json.dumps(record,indent=2)+'\n')
    print(json.dumps(record,indent=2))

if __name__=='__main__':main()
