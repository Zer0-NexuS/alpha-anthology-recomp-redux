"""Private input vectors executed from Zero2Alpha's own original controller code."""
import hashlib,json,random,struct
from verified_module import load_module,ROOT
from verify_gold_controls159 import InputKernel

def original(module,assignments,rapid,player,physical,phase):
    k=InputKernel(module);k.r[29]=0x1d10000;k.r[19]=0x1d00000;k.r[20]=rapid
    k.store(0x1d10050,player,4);k.store(0x1d10060,0x1d20000,4)
    k.store(0x77ce90+player,phase,1)
    for index,value in enumerate(assignments):k.store(0x1d00000+index,value,1)
    native_masks=struct.unpack_from('<8H',module,0x4f8530-0x1f0000)
    raw_masks=[0x2000,0x8000,0x4000,0x1000,*native_masks[:6],0x800,0x100,*native_masks[6:]]
    raw=sum(mask for bit,mask in enumerate(raw_masks)if physical&(1<<bit));k.r[18]=raw
    pc=0x214620
    for _ in range(2048):
        if pc==0x21487c:break
        if not 0x214620<=pc<0x21487c:raise ValueError('Zero2Alpha controller oracle escaped source bound')
        control=k.execute(pc)
        if control is None:pc+=4
        else:
            if k.execute(pc+4)is not None:raise ValueError('Zero2Alpha controller branch in delay slot')
            kind,pc=control
            if kind!='branch':raise ValueError('Unexpected Zero2Alpha input call/return')
    else:raise ValueError('Zero2Alpha controller oracle instruction limit')
    result=k.load(0x1d20000,2)
    return (physical&0xc00)|(result&15)|((result&0x700)>>4)|((result&0x7000)>>5),k.load(0x77ce90+player,1),raw

def main():
    _,module=load_module(348)
    assert hashlib.sha256(module).hexdigest()=='7eeac4c77041f3498b0ab7aecef841978d3687cf1880456e5a95a3ce93121e54'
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
    rng=random.Random(178)
    for _ in range(32):case([rng.randrange(18)for _ in range(8)],rng.randrange(256),[rng.randrange(0x4000)for _ in range(32)])
    data=b'Z2NCTL01'+struct.pack('<I',len(rows))+b''.join(rows)
    (ROOT/'cache/tests/zero2alpha_controller_vectors178.bin').write_bytes(data)
    proof={'module_sha256':hashlib.sha256(module).hexdigest(),'source_range':['214620','21487C'],
           'physical_table':'4F8530','action_table':'4F8540','rapid_phase':'77CE90','profile':3,
           'cases':cases,'rows':len(rows),'both_players':True,'assignments':18,'slots':8,
           'raw_pad_words':True,'rapid_hold_release_select':True,'runtime_decoder':False,
           'vector_sha256':hashlib.sha256(data).hexdigest(),
           'generator_sha256':hashlib.sha256((ROOT/'tools/verify_zero2alpha_controls178.py').read_bytes()).hexdigest(),
           'input_kernel_sha256':hashlib.sha256((ROOT/'tools/verify_gold_controls159.py').read_bytes()).hexdigest(),
           'base_kernel_sha256':hashlib.sha256((ROOT/'tools/verify_training_dispatch.py').read_bytes()).hexdigest()}
    (ROOT/'evidence/zero2alpha178/Original_Controller_Vectors.json').write_text(json.dumps(proof,indent=2)+'\n')
    print(json.dumps(proof,indent=2))

if __name__=='__main__':main()
